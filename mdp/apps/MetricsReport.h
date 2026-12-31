#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <sys/resource.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <mdp/coinbase/Feed.h>
#include <mdp/common/Instrument.h>
#include <mdp/common/Metrics.h>

/*
 * Writes one live session to two local files, which must not already exist:
 *   <prefix>.jsonl        start record, periodic checkpoints, end record
 *   <prefix>_samples.csv  one row per market_trades message
 *
 * Counters are cumulative. A file without an end record belongs to a run
 * that was forcibly terminated; everything up to its last checkpoint is valid.
 */

namespace mdp{

inline constexpr std::chrono::seconds CHECKPOINT_INTERVAL{10};
inline constexpr std::chrono::seconds STALL_TIMEOUT{30};

class MetricsReport{
private:
    static constexpr std::size_t MAX_SAMPLES = 4096;

    using Clock = std::chrono::steady_clock;

    Metrics& metrics;
    const coinbase::SequenceTracker& sequence;
    std::filesystem::path directory;
    std::ofstream records;
    std::ofstream samples;
    Clock::time_point started{Clock::now()};
    Clock::time_point last_checkpoint{started};

    static std::ofstream create(const std::string& path){
        std::ofstream file{path, std::ios::out | std::ios::noreplace};
        if (!file) throw std::runtime_error{"Cannot create metrics file (it must not exist): " + path};
        return file;
    }

    static std::string utc_now(){
        return std::format("{:%FT%TZ}",
            std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now()));
    }

    static std::string escape(std::string_view text){
        std::string out;
        for (char c : text){
            if (c == '"' || c == '\\') out += '\\';
            out += c < ' ' || c > '~' ? ' ' : c;
        }
        return out;
    }

    static double cpu_seconds(){
        rusage usage{};
        getrusage(RUSAGE_SELF, &usage);
        const auto seconds = [](const timeval& t){
            return static_cast<double>(t.tv_sec) + static_cast<double>(t.tv_usec) / 1e6;
        };
        return seconds(usage.ru_utime) + seconds(usage.ru_stime);
    }

    static std::int64_t resident_bytes(){
        std::int64_t total = 0, resident = 0;
        std::ifstream{"/proc/self/statm"} >> total >> resident;
        return resident * sysconf(_SC_PAGESIZE);
    }

    void write_samples(){
        const auto field = [](const std::optional<std::chrono::nanoseconds>& value){
            return value ? std::to_string(value->count()) : std::string{};
        };
        for (const auto& s : metrics.samples)
            samples << std::format("{},{},{},{},{}\n", s.ts_recv.time_since_epoch().count(),
                                   s.trades, s.parse.count(), field(s.persist), field(s.total));
        samples.flush();
        if (!samples) throw std::runtime_error{"Cannot write metrics samples"};
        metrics.samples.clear();
    }

    // Samples go first, so a checkpoint never counts a message whose sample is not on disk
    void write_record(std::string_view type, std::string_view extra = {}){
        write_samples();

        std::error_code ec;
        const auto space = std::filesystem::space(directory, ec);
        const auto disk_free = ec ? std::int64_t{-1} : static_cast<std::int64_t>(space.available);
        const auto file_bytes = static_cast<std::int64_t>(records.tellp()) +
                                static_cast<std::int64_t>(samples.tellp());

        const auto& m = metrics;
        records
            << std::format(R"({{"type":"{}","time":"{}","elapsed_s":{:.3f})", type, utc_now(),
                           std::chrono::duration<double>(Clock::now() - started).count())
            << std::format(R"(,"messages":{},"market_trades":{},"heartbeats":{},"subscriptions":{},"other_messages":{},"snapshots":{},"updates":{})",
                           m.messages, m.market_trades, m.heartbeats, m.subscriptions,
                           m.other_messages, m.snapshots, m.updates)
            << std::format(R"(,"raw_trades":{},"normalized_trades":{},"skipped_trades":{})",
                           m.raw_trades, m.normalized_trades, m.raw_trades - m.normalized_trades)
            << std::format(R"(,"submitted_batches":{},"submitted_trades":{},"committed_batches":{},"failed_batches":{},"uncertain_batches":{},"inserted_trades":{},"conflict_trades":{})",
                           m.submitted_batches, m.submitted_trades, m.committed_batches,
                           m.failed_batches, m.uncertain_batches, m.inserted_trades, m.conflict_trades)
            << std::format(R"(,"sequence_highest":{},"sequence_gaps":{},"sequence_skipped":{},"sequence_out_of_order":{})",
                           sequence.highest_sequence, sequence.gaps, sequence.skipped, sequence.out_of_order)
            << std::format(R"(,"cpu_s":{:.3f},"rss_bytes":{},"disk_free_bytes":{},"file_bytes":{}{}}})",
                           cpu_seconds(), resident_bytes(), disk_free, file_bytes, extra)
            << '\n';
        flush_records();
    }

    void flush_records(){
        records.flush();
        if (!records) throw std::runtime_error{"Cannot write metrics records"};
    }

public:
    MetricsReport(const std::string& prefix, Metrics& metrics, const InstrumentMap& instruments,
                  const coinbase::SequenceTracker& sequence)
        : metrics{metrics}, sequence{sequence},
          directory{std::filesystem::absolute(prefix).parent_path()},
          records{create(prefix + ".jsonl")}, samples{create(prefix + "_samples.csv")}{
        metrics.samples.reserve(MAX_SAMPLES);

        std::string loaded;
        for (const auto& [symbol, inst] : instruments)
            loaded += std::format(R"({}{{"symbol":"{}","id":{},"price_scale":{},"size_scale":{}}})",
                                  loaded.empty() ? "" : ",", escape(symbol),
                                  inst.instrument_id, inst.price_scale, inst.size_scale);

        const char* commit = std::getenv("MDP_METRICS_COMMIT");
        utsname host{};
        uname(&host);
#ifdef NDEBUG
        constexpr std::string_view build = "release";
#else
        constexpr std::string_view build = "debug";
#endif

        records
            << std::format(R"({{"type":"start","time":"{}","commit":"{}","build":"{}","compiler":"{}","host":"{}","kernel":"{}","cpus":{})",
                           utc_now(), escape(commit ? commit : "unknown"), build, escape(__VERSION__),
                           escape(host.nodename), escape(host.release), sysconf(_SC_NPROCESSORS_ONLN))
            << std::format(R"(,"instruments":[{}],"checkpoint_s":{},"stall_timeout_s":{})",
                           loaded, CHECKPOINT_INTERVAL.count(), STALL_TIMEOUT.count())
            << R"(,"boundaries":{"T0":"message available, after WebSocketConn::read returns","T1":"decode completed","T2":"submission begins, before the transaction opens","T3":"commit confirmed"})"
            << R"(,"latencies":{"parse_ns":"T1-T0, market_trades messages only","persist_ns":"T3-T2, confirmed commits only","receive_to_commit_ns":"T3-T0, confirmed commits only"}})"
            << '\n';
        flush_records();

        samples << "ts_recv_ns,trades,parse_ns,persist_ns,receive_to_commit_ns\n";
        write_samples();
    }

    // Called between messages, outside every measured interval
    void checkpoint_if_due(){
        const auto now = Clock::now();
        if (now - last_checkpoint < CHECKPOINT_INTERVAL && metrics.samples.size() < MAX_SAMPLES) return;
        last_checkpoint = now;
        write_record("checkpoint");
    }

    void finish(std::string_view status, std::string_view error = {}){
        write_record("end", std::format(R"(,"status":"{}","error":"{}")", status, escape(error)));
    }
};
}
