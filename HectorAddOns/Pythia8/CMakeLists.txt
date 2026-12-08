#--- searching for Pythia 8
set(PYTHIA8_DIRS $ENV{PYTHIA8_DIR} /usr /usr/local /opt/pythia8)
find_library(PYTHIA8 pythia8 HINTS ${PYTHIA8_DIRS} PATH_SUFFIXES lib)
find_path(PYTHIA8_INCLUDE NAMES Pythia8/Pythia.h HINTS ${PYTHIA8_DIRS} PATH_SUFFIXES include include/Pythia8 include/pythia8)

if(NOT PYTHIA8)
  return()
endif()

hector_build(HectorPythia8 SOURCES src/*.cc
    EXT_LIBS ${PYTHIA8} dl
    EXT_HEADERS ${PYTHIA8_INCLUDE} ${CMAKE_CURRENT_SOURCE_DIR}
    TESTS test/*.cc
    UTILS utils/event_parser.cc
    OPTIONS "-Wno-misleading-indentation"
    INSTALL_COMPONENT pythia8)

# the utility plotting the generated events needs the ROOT add-on (configured beforehand, see ../CMakeLists.txt)
if(TARGET HectorROOT)
  add_executable(single_diffractive utils/single_diffractive.cc)
  set_target_properties(single_diffractive PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
  target_link_libraries(single_diffractive Hector2 HectorPythia8 HectorROOT ${PYTHIA8} dl)
  target_include_directories(single_diffractive PRIVATE ${PYTHIA8_INCLUDE})
endif()

# these tests load the add-on library at runtime, as applications do: they must be able to find it
foreach(_t generator generator_factory)
  if(BUILD_TESTS AND TEST ${_t})
    set_tests_properties(${_t} PROPERTIES
        ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:HectorPythia8>:$ENV{LD_LIBRARY_PATH}")
  endif()
endforeach()
