cmake_minimum_required(VERSION 3.20)
project(prediction_server VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(PREDICTION_BUILD_GRPC "Build gRPC server and client" ON)
include(CTest)
add_library(prediction_core
  src/gbdt_backend.cc
  src/gbdt_tree.cc
)
target_include_directories(prediction_core PUBLIC include)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(prediction_core PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(BUILD_TESTING)
  find_package(Threads REQUIRED)
  add_executable(score_rows tests/score_rows.cc)
  target_link_libraries(score_rows PRIVATE prediction_core)
  add_executable(backend_test tests/backend_test.cc)
  target_link_libraries(backend_test PRIVATE prediction_core Threads::Threads)
  add_test(NAME backend_test COMMAND backend_test ${CMAKE_CURRENT_SOURCE_DIR}/models/movie_gbdt/v1/model.txt)
endif()
if(PREDICTION_BUILD_GRPC)
  # Use the same exported targets that gRPC's package config imports.
  find_package(Protobuf CONFIG QUIET)
  if(NOT Protobuf_FOUND)
    find_package(Protobuf REQUIRED)
  endif()
  find_package(gRPC CONFIG REQUIRED)
  find_package(nlohmann_json CONFIG REQUIRED)
  set(GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
  file(MAKE_DIRECTORY ${GENERATED_DIR})
  set(PROTO ${CMAKE_CURRENT_SOURCE_DIR}/proto/prediction.proto)
  add_custom_command(
    OUTPUT ${GENERATED_DIR}/prediction.pb.cc ${GENERATED_DIR}/prediction.pb.h
           ${GENERATED_DIR}/prediction.grpc.pb.cc ${GENERATED_DIR}/prediction.grpc.pb.h
    COMMAND protobuf::protoc ARGS --proto_path=${CMAKE_CURRENT_SOURCE_DIR}/proto
      --cpp_out=${GENERATED_DIR} --grpc_out=${GENERATED_DIR}
      --plugin=protoc-gen-grpc=$<TARGET_FILE:gRPC::grpc_cpp_plugin> ${PROTO}
    DEPENDS ${PROTO} protobuf::protoc gRPC::grpc_cpp_plugin VERBATIM)
  add_library(prediction_proto ${GENERATED_DIR}/prediction.pb.cc ${GENERATED_DIR}/prediction.grpc.pb.cc)
  target_include_directories(prediction_proto PUBLIC ${GENERATED_DIR})
  target_link_libraries(prediction_proto PUBLIC protobuf::libprotobuf gRPC::grpc++)
  add_executable(prediction_server
    src/server.cc
    src/model_registry.cc
    src/prediction_rpc_service.cc
  )
  target_link_libraries(prediction_server PRIVATE prediction_core prediction_proto nlohmann_json::nlohmann_json)
  add_executable(prediction_client src/client.cc)
  target_include_directories(prediction_client PRIVATE include)
  target_link_libraries(prediction_client PRIVATE prediction_proto)
  if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    add_test(NAME grpc_smoke COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/grpc_smoke.py
      $<TARGET_FILE:prediction_server> $<TARGET_FILE:prediction_client> ${CMAKE_CURRENT_SOURCE_DIR}/config/models.json)
    set_tests_properties(grpc_smoke PROPERTIES TIMEOUT 20)
  endif()
endif()
