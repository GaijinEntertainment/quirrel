add_executable(sqrat_tests sqrat_tests.cpp)

target_link_libraries(sqrat_tests squirrel sqstdlib quirrel-compiler)
target_include_directories(sqrat_tests PRIVATE "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/sqrat/include>")
