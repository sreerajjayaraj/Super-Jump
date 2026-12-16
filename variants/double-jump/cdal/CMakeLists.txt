cmake_minimum_required(VERSION 3.24)
project(SuperJumpDoubleJumpCDAL LANGUAGES CXX RC)
include(../../cdal/SuperJump.cmake)
super_jump_variant(DoubleJump source source/SuperJump.cpp)
