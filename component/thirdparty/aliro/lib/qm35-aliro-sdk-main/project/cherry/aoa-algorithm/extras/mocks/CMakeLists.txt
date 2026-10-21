cmake_minimum_required(VERSION 3.20)

find_package(googletest REQUIRED)

target_sources(aoa_algorithm_impl PRIVATE src/mock_aoa_algorithm.cc)

target_include_directories(aoa_algorithm_impl PUBLIC include)

target_link_libraries(aoa_algorithm_impl PUBLIC gmock)
