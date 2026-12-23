# ESP-IDF project file, used by idf.py. The host tests have their own project in host_test/.
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project({{project_slug}})
