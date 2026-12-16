cmake_minimum_required(VERSION 3.24)
project(SuperJumpThirdPalmCDAL LANGUAGES CXX RC)
include(../../cdal/SuperJump.cmake)
super_jump_variant(ThirdPalm src src/Runtime.cpp src/BoostConfig.cpp src/SessionLog.cpp)
