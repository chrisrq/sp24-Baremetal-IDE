# CMakeLists definitions for target `shazam_demo`.

#################################
# Build Configuration
#################################

# Source Files
add_executable(shazam_demo
  src/main.c
  src/kiss_fft.c
)

# Header Files
target_include_directories(shazam_demo PUBLIC include)

#################################
# Dependencies
#################################

target_link_libraries(shazam_demo PRIVATE 
  -L${CMAKE_BINARY_DIR}/glossy -Wl,--whole-archive glossy -Wl,--no-whole-archive m
)

if (PROF_COV)
  target_link_libraries(shazam_demo PRIVATE gcov)
endif()
