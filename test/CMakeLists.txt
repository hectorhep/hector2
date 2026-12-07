if(NOT ${BUILD_TESTS})
  return()
endif()

#----- build all tests and link them to the core library

file(GLOB executables_noroot RELATIVE ${HECTOR_TEST_DIR} *.cc)
foreach(exec_src ${executables_noroot})
    string(REGEX REPLACE "(test_|.cc)" "" exec_bin ${exec_src})
    add_executable(${exec_bin} ${exec_src})
    target_link_libraries(${exec_bin} Hector2 ${HECTOR_DEPENDENCIES})
    target_compile_definitions(${exec_bin} PRIVATE HECTOR_TEST_DATA_DIR="${HECTOR_TEST_DIR}/data")
    add_test(NAME ${exec_bin} COMMAND ${exec_bin})
    set_tests_properties(${exec_bin} PROPERTIES SKIP_RETURN_CODE 77)
#    set_tests_properties(${exec_bin} PROPERTIES PASS_REGULAR_EXPRESSION "Passed")
endforeach()

file(GLOB py_tests RELATIVE ${PROJECT_SOURCE_DIR}/test *.py)
foreach(_files ${py_tests})
  configure_file(${_files} ${_files} COPYONLY)
endforeach()


#----- command-line interface smoke tests, on the Twiss fixtures
add_test(NAME hector_cli_lhc COMMAND hector -i ${HECTOR_TEST_DIR}/data/twiss_lhcb1_ip5.tfs -s 1 -n 200)
add_test(NAME hector_cli_synthetic COMMAND hector -i ${HECTOR_TEST_DIR}/data/twiss_synthetic.tfs -s 1 -n 20 --max-s 112)
