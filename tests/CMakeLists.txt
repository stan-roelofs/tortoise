set(SOURCES
    src/test_bencode.cpp
    src/test_bitfield.cpp
    src/test_hash.cpp
    src/test_ip_address.cpp
    src/test_metainfo.cpp
    src/test_message_queue.cpp
    src/test_peer_id.cpp
    src/test_tracker_list.cpp
    src/test_url.cpp
)

add_executable(tortoise_test ${SOURCES})
target_link_libraries(tortoise_test tortoise GTest::gtest_main)
target_include_directories(tortoise_test PRIVATE ${CMAKE_SOURCE_DIR}/tortoise)

include(GoogleTest)
gtest_discover_tests(tortoise_test)