project(megextract)

find_package(cxxopts REQUIRED)

add_executable(${PROJECT_NAME} src/main.cpp)

target_link_libraries(${PROJECT_NAME}
  PRIVATE
    cxxopts::cxxopts
    openglyph::openglyph
    khepri::khepri
)

include(CTest)
if (BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter)
    if (Python3_Interpreter_FOUND)
        add_test(NAME megextract
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/megextract_test.py
                    --exe $<TARGET_FILE:${PROJECT_NAME}>)
    endif()
endif()
