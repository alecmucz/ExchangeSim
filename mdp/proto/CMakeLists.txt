# Data Schemas
add_library(mdp_proto STATIC)
target_link_libraries(mdp_proto
        PUBLIC
        protobuf::libprotobuf)
target_include_directories(mdp_proto
        PUBLIC
        ${CMAKE_CURRENT_BINARY_DIR})
protobuf_generate(
        TARGET mdp_proto
        PROTOS ${MDP_PROTO_DIR}/marketdata/trade.proto
        IMPORT_DIRS ${MDP_PROTO_DIR}
        PROTOC_OUT_DIR ${CMAKE_CURRENT_BINARY_DIR})
