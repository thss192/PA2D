project(extensions)

file(GLOB SOURCE_FILES CONFIGURE_DEPENDS 
    "graphics/src/*.cpp"
    "extensions.cpp"
    "filter/src/*.cpp"   # Ìí¼ÓÁËÂË¾µÄ£¿é
)

add_executable(extensions ${SOURCE_FILES})

# Á´½Ópa2d¾²Ì¬¿â
target_link_libraries(extensions PRIVATE pa2d)

target_include_directories(extensions PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/filter/include
    ${CMAKE_CURRENT_SOURCE_DIR}/compiler/include
)
# Non-MSVC compilers need -mavx2 to enable _mm256_* intrinsics
if(NOT MSVC)
    target_compile_options(extensions PRIVATE -mavx2 -mfma)
endif()
