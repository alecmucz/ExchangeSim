# Data Schemas
add_library(mdp_proto STATIC)
protobuf_generate(
        TARGET mdp_proto
        PROTOS ${MDP_PROTO_DIR}/marketdata/trade.proto
        IMPORT_DIRS ${MDP_PROTO_DIR}
        PROTOC_OUT_DIR ${CMAKE_CURRENT_BINARY_DIR})
target_include_directories(mdp_proto
        PUBLIC ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(mdp_proto
        PUBLIC protobuf::libprotobuf)
