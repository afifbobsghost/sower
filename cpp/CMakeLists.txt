cmake_minimum_required(VERSION 3.18)
project(sower CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra)

# OpenCV: core, imgproc, imgcodecs (and videoio for a real camera). sudo apt install libopencv-dev has everything.
find_package(OpenCV QUIET COMPONENTS core imgproc imgcodecs)
if(OpenCV_FOUND)
  set(OPENCV_LIBS ${OpenCV_LIBS})
  set(OPENCV_INCLUDES ${OpenCV_INCLUDE_DIRS})
else()                                       # no CMake config installed: look for the libraries directly
  find_path(OPENCV_INCLUDE_DIR opencv2/core.hpp PATH_SUFFIXES opencv4 REQUIRED)
  foreach(m core imgproc imgcodecs)
    find_library(OPENCV_LIB_${m} opencv_${m} REQUIRED)
    list(APPEND OPENCV_LIBS ${OPENCV_LIB_${m}})
  endforeach()
  set(OPENCV_INCLUDES ${OPENCV_INCLUDE_DIR})
endif()
find_library(OPENCV_VIDEOIO_LIB opencv_videoio)

add_library(sower_core
  src/settings.cpp
  src/classifier.cpp
  src/spot_map.cpp
  src/mission.cpp
  src/field_sim.cpp
  src/camera.cpp
  src/serial_port.cpp
  src/truck_robot.cpp
)
target_include_directories(sower_core PUBLIC include ${OPENCV_INCLUDES})
target_link_libraries(sower_core PUBLIC ${OPENCV_LIBS})

add_executable(run_sim apps/run_sim.cpp)
target_link_libraries(run_sim sower_core)

# The live simulator windows need SFML (sudo apt install libsfml-dev, the same as the labs). Without it run_sim still works, without --window.
find_package(SFML 2.5 COMPONENTS graphics window system QUIET)
if(SFML_FOUND)
  add_library(sower_window src/window.cpp)
  target_link_libraries(sower_window PUBLIC sower_core sfml-graphics sfml-window sfml-system)
  target_link_libraries(run_sim sower_window)
  target_compile_definitions(run_sim PRIVATE SOWER_HAS_SFML)
endif()

if(OPENCV_VIDEOIO_LIB)
  target_compile_definitions(sower_core PUBLIC SOWER_HAS_VIDEOIO)
  target_link_libraries(sower_core PUBLIC ${OPENCV_VIDEOIO_LIB})
endif()

add_executable(run_truck apps/run_truck.cpp)
target_link_libraries(run_truck sower_core)

enable_testing()
foreach(t test_classifier test_spot_map test_sim test_serial)
  add_executable(${t} tests/${t}.cpp)
  target_link_libraries(${t} sower_core util pthread)
  add_test(NAME ${t} COMMAND ${t} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/..)
endforeach()
