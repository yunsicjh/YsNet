# 收集当前 src/base 目录下的所有源码文件
file(GLOB_RECURSE BASE_SRCS "base/*.cc")
file(GLOB_RECURSE NET_SRCS "net/*.cc")

# 将它们打包构建为一个静态库 libysnet.a
add_library(ysnet STATIC ${BASE_SRCS} ${NET_SRCS})

# 为 ysnet 目标配置头文件搜索路径 (Target-based 最佳实践)
target_include_directories(ysnet 
PUBLIC 
${CMAKE_SOURCE_DIR}/src  #允许 #include "base/Timestamp.h" 或 "net/Channel.h"
${CMAKE_SOURCE_DIR}/include #允许引入外部暴露头文件
)

# 链接系统线程库 (pthread)
target_link_libraries(ysnet PUBLIC pthread)
