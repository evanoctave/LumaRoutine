# Portable C: no ESP-IDF headers here, so host_test/ and host_sim/ compile the same file.
idf_component_register(SRCS "device_logic.c" INCLUDE_DIRS "include")
