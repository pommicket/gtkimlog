cmake_minimum_required(VERSION 3.5...3.25)
project(gtkimlog)
add_executable(gtkimlog main.c)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK3 REQUIRED gtk+-3.0)

target_link_libraries(gtkimlog ${GTK3_LIBRARIES})
target_include_directories(gtkimlog PUBLIC ${GTK3_INCLUDE_DIRS})
target_compile_options(gtkimlog PUBLIC ${GTK3_CFLAGS_OTHER} -Wall)
