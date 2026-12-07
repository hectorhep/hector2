if(NOT ${BUILD_TESTS})
  return()
endif()

#----- build all tests and link them to the core library

file(GLOB test_sources RELATIVE ${HECTOR_TEST_DIR} *.cc)
foreach(test_source ${test_sources})
  get_filename_component(test_name ${test_source} NAME_WE)
  add_executable(${test_name} ${test_source})
  target_link_libraries(${test_name} Hector2 ${HECTOR_DEPENDENCIES})
  target_compile_definitions(${test_name} PRIVATE HECTOR_TEST_DATA_DIR="${HECTOR_TEST_DIR}/data")
  add_test(NAME ${test_name} COMMAND ${test_name})
  set_tests_properties(${test_name} PROPERTIES SKIP_RETURN_CODE 77)
endforeach()

file(GLOB py_tests RELATIVE ${PROJECT_SOURCE_DIR}/test *.py)
foreach(_files ${py_tests})
  configure_file(${_files} ${_files} COPYONLY)
endforeach()


#----- command-line interface smoke tests, on the Twiss fixtures
add_test(NAME hector_cli_lhc COMMAND hector -i ${HECTOR_TEST_DIR}/data/twiss_lhcb1_ip5.tfs -s 1 -n 200)
add_test(NAME hector_cli_synthetic COMMAND hector -i ${HECTOR_TEST_DIR}/data/twiss_synthetic.tfs -s 1 -n 20 --max-s 112)
