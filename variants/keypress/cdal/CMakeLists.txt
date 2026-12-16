cmake_minimum_required(VERSION 3.24)
project(SuperJumpKeypressCDAL LANGUAGES CXX RC)
include(../../cdal/SuperJump.cmake)
super_jump_variant(Keypress source source/SuperJump.cpp)
