cmake_minimum_required(VERSION 3.16)
project(siren_detector VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(SIREN_SANITIZE "Build with sanitizers: address | undefined | thread (empty = off)" "")
option(SIREN_WERROR "Treat warnings as errors" OFF)

add_library(siren STATIC src/fft.cpp src/wav.cpp src/detector.cpp)
target_include_directories(siren PUBLIC include)
target_compile_options(siren PUBLIC -Wall -Wextra -Wpedantic)
if(SIREN_WERROR)
  target_compile_options(siren PUBLIC -Werror)
endif()
if(SIREN_SANITIZE)
  target_compile_options(siren PUBLIC -fsanitize=${SIREN_SANITIZE} -fno-omit-frame-pointer -g)
  target_link_options(siren PUBLIC -fsanitize=${SIREN_SANITIZE})
endif()

add_executable(siren_detect apps/siren_detect.cpp)
add_executable(gen_signal   apps/gen_signal.cpp)
add_executable(evaluate     apps/evaluate.cpp)
foreach(t siren_detect gen_signal evaluate)
  target_link_libraries(${t} PRIVATE siren)
endforeach()

enable_testing()
add_executable(test_siren tests/test_main.cpp)
target_link_libraries(test_siren PRIVATE siren)
add_test(NAME unit_and_functional COMMAND test_siren)

# End-to-end CLI checks: synthesise a WAV, run the detector, assert on the exit code.
function(siren_cli_test name type noise snr expect)
  add_test(NAME cli_${name}
    COMMAND ${CMAKE_COMMAND}
      -DGEN=$<TARGET_FILE:gen_signal> -DDET=$<TARGET_FILE:siren_detect>
      -DTYPE=${type} -DNOISE=${noise} -DSNR=${snr} -DEXPECT=${expect}
      -DOUT=${CMAKE_BINARY_DIR}/cli_${name}.wav -P ${CMAKE_SOURCE_DIR}/tests/cli_check.cmake)
endfunction()
siren_cli_test(wail_clean   wail  ""     0  siren)
siren_cli_test(yelp_pink    yelp  pink   5  siren)
siren_cli_test(hilo_white   hilo  white  5  siren)
siren_cli_test(horn         horn  ""     0  horn)
siren_cli_test(noise_pink   pink  ""     0  none)

add_custom_target(validate COMMAND evaluate --seeds 10 --csv ${CMAKE_BINARY_DIR}/results.csv
                  COMMENT "Running synthetic-data validation sweep" USES_TERMINAL)
