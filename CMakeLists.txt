#模块 1：声明最低版本与项目元信息
cmake_minimum_required(VERSION 3.12)
project(YsNet 
VERSION 1.0.0 
DESCRIPTION "A based on Reactor pattern C++ network"
LANGUAGES CXX)

#模块 2：规范 C++ 语言标准与工具链支持
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON) 
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

#模块3:工业级严谨的编译选项与警告配置
# 统一设置编译警告与选项
add_compile_options(
    -Wall             # 开启基础常见警告
    -Wextra            # 开启更多严格警告
    -Werror            # 致命级别：将所有警告直接作为编译错误，杜绝带病运行
    -Wconversion       # 警告潜在的隐式类型缩窄转换（如 int64 隐式转 int32 导致溢出）
    -Wshadow           # 警告局部变量覆盖外层作用域变量
    -g                 # 生成调试符号，便于 GDB / Core Dump 分析
)

#模块 4：统一产物输出路径
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

#构建选项开关
option(BUILD_TESTS "Build unit tests" ON)
option(BUILD_EXAMPLES "Build examples" ON)


#模块 6：挂载子目录
# 引入核心源码子目录
add_subdirectory(src)

# 按需引入测试目录
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# 按需引入示例程序目录
if(BUILD_EXAMPLES)
    # 后续 Phase 5 实现示例时放开
    # add_subdirectory(example)
endif()


