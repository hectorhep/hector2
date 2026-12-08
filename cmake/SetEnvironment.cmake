#----- check if we are building from CERN's lxplus machines

if($ENV{HOSTNAME} MATCHES "^lxplus[0-9]+.cern.ch")
  message(STATUS "Compiling on LXPLUS")
  set(LXPLUS TRUE)
endif()

#----- check the gcc/clang version

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wno-long-long -pedantic-errors -std=c++11 -g -fPIC")
else()
  if(CMAKE_CXX_COMPILER_VERSION VERSION_GREATER 4.9)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wno-long-long -pedantic-errors -std=c++11 -g -fPIC")
  else()
    if(LXPLUS)
      message(FATAL_ERROR "gcc version >= 4.9 is required.\nYou may try to source:\n\t/cvmfs/sft.cern.ch/lcg/external/gcc/4.8.4/x86_64-slc6/setup.sh")
    else()
      message(FATAL_ERROR "gcc version >= 4.9 is required")
    endif()
  endif()
endif()

#----- Eigen for physics

if(LXPLUS)
  set(BASE_DIR "/cvmfs/sft.cern.ch/lcg/external")
  find_library(CLHEP_LIB CLHEP REQUIRED HINTS "${BASE_DIR}/clhep/2.2.0.4/x86_64-slc6-gcc48-opt/lib")
  find_path(CLHEP_INCLUDE CLHEP HINTS "${BASE_DIR}/clhep/2.2.0.4/x86_64-slc6-gcc48-opt/include")
else()
  find_package(Eigen3 REQUIRED NO_MODULE)
  message(STATUS "Eigen found")
endif()

include_directories(${EIGEN3_INCLUDE_DIR})

#----- HepMC for I/O

find_library(HEPMC_LIB HepMC)
find_path(HEPMC_INCLUDE HepMC)
