# Portable C: no ESP-IDF headers here, so host_test/ can compile the same file.
idf_component_register(SRCS "app_logic.c" INCLUDE_DIRS "include")
