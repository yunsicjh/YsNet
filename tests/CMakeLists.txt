# 定义测试辅助宏：方便快速添加新的测试可执行程序
# 只要调用 add_ysnet_test(test_xxx test_xxx.cc)，就会自动链接 libysnet.a 并注册到 ctest
find_package(GTest QUIET)
if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.18.0
    )
    FetchContent_MakeAvailable(googletest)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
endif()

function(add_ysnet_test target_name source_file)
    add_executable(${target_name} ${source_file})
    target_link_libraries(${target_name} PRIVATE ysnet GTest::Main
    )
    add_test(NAME ${target_name} COMMAND ${target_name} )
endfunction()


# 示例：待会我们要跑的 Timestamp 测试用例
add_ysnet_test(test_timestamp test_timestamp.cc)
add_ysnet_test(test_current_thread test_current_thread.cc)
add_ysnet_test(test_fixed_buffer test_fixed_buffer.cc)
add_ysnet_test(test_logger test_logger.cc)
add_ysnet_test(test_logfile test_logfile.cc)
add_ysnet_test(test_reactor test_reactor.cc)