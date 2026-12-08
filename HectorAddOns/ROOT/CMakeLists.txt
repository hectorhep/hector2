#--- searching for ROOT
find_package(ROOT QUIET)
if(NOT ${ROOT_FOUND})
  return()
endif()

hector_build(HectorROOT SOURCES src/*.cc
    EXT_LIBS ${ROOT_LIBRARIES}
    EXT_HEADERS ${ROOT_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR}
    DEFINITIONS ${ROOT_DEFINITIONS}
    TESTS test/*.cc
    UTILS utils/*.cc
    INSTALL_COMPONENT root)

# smoke tests of the utilities on the Twiss fixtures: the plots are produced in a scratch directory
if(BUILD_TESTS)
  set(_fixture ${PROJECT_SOURCE_DIR}/test/data/twiss_lhcb1_ip5.tfs)
  file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/smoke)
  add_test(NAME hitmap_smoke
           COMMAND hitmap --twiss-file ${_fixture} --s-pos 100 --num-parts 100 --show-every 50 --range-x 100 --range-y 100
           WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/smoke)
  add_test(NAME drawer_smoke
           COMMAND drawer -i ${_fixture} -n 20 --max-s 100
           WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/smoke)
  # an empty hitmap (particles outside the window) is a failure of the test
  set_tests_properties(hitmap_smoke PROPERTIES FAIL_REGULAR_EXPRESSION "outside the histogram window")
endif()
