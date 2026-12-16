cmake_minimum_required(VERSION 3.24)
project(SuperJumpCDAL LANGUAGES CXX RC ASM_MASM)

include(SuperJump.cmake)
add_subdirectory(../double-jump/cdal DoubleJump)
add_subdirectory(../keypress/cdal Keypress)
add_subdirectory(../third-palm/cdal ThirdPalm)

option(BUILD_TESTING "Build the offline Super Jump tests" OFF)
if(BUILD_TESTING)
  enable_testing()
  include(tests.cmake)
endif()
