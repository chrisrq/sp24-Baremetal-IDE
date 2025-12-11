# CMakeLists definitions for target `demo`.

#################################
# Build Configuration
#################################

# Source Files
add_executable(demo
  src/main.c
  ../platform/dsp24/src/hal_i2s_dsp25.c
  ../platform/dsp24/src/hal_mmio.c
)

# Header Files
target_include_directories(demo PUBLIC include
  ../platform/dsp24/inc
  ../platform/dsp24
)

# Compilation Options
target_compile_options(demo PRIVATE -march=rv64gcv)

#################################
# Dependencies
#################################

target_link_libraries(demo PRIVATE 
  spi
  i2c
  pwm
  intel-pll
  -L${CMAKE_BINARY_DIR}/glossy -Wl,--whole-archive glossy -Wl,--no-whole-archive
)

if (PROF_COV)
  target_link_libraries(demo PRIVATE gcov)
endif()
