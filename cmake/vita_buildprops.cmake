message("Set CMAKE Flags for Vita.")
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

if(POLICY CMP0077)
    cmake_policy(SET CMP0077 NEW)
endif()

if(NOT VITA_MKSFOEX_FLAGS)
    set(VITA_MKSFOEX_FLAGS "-d ATTRIBUTE2=12") # ATTRIBUTE2=12 specifies we need more RAM.  
endif()
