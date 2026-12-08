#--- searching for Python and pybind11
find_package(Python 3 QUIET COMPONENTS Interpreter Development.Module)
if(NOT Python_FOUND)
  return()
endif()
find_package(pybind11 CONFIG QUIET)
if(NOT pybind11_FOUND)
  message(STATUS "Python found, but not pybind11: skipping the Python add-on")
  return()
endif()

message(STATUS "Building HectorPython add-on (pyhector module, pybind11 ${pybind11_VERSION}, Python ${Python_VERSION})")
pybind11_add_module(pyhector src/PythonWrapper.cc)
target_link_libraries(pyhector PRIVATE ${lib_name})
target_include_directories(pyhector PRIVATE ${PROJECT_SOURCE_DIR})
# the module is built next to the (copied) Python scripts, which therefore find it without any PYTHONPATH
set_target_properties(pyhector PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/test")

if(BUILD_TESTS)
  configure_file(test/test_pyhector.py ${PROJECT_BINARY_DIR}/test/test_pyhector.py COPYONLY)
  add_test(NAME test_pyhector COMMAND ${Python_EXECUTABLE} ${PROJECT_BINARY_DIR}/test/test_pyhector.py)
  set_tests_properties(test_pyhector PROPERTIES ENVIRONMENT "PYTHONPATH=${PROJECT_BINARY_DIR}/test;HECTOR_TEST_DATA=${PROJECT_SOURCE_DIR}/test/data")
endif()

install(TARGETS pyhector
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/python
        COMPONENT python)
