add_executable(image_tests
    main.cpp
    image_tests.cpp
)

set_compiler_options(image_tests)

find_package(Boost REQUIRED
    unit_test_framework
)
target_include_directories(image_tests PRIVATE ${Boost_INCLUDE_DIRS})

target_link_libraries(image_tests PRIVATE
    ${Boost_LIBRARIES}
    image
    common
)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
    target_link_libraries(image_tests PRIVATE stdc++fs)
endif()

add_test(NAME image COMMAND image_tests)
