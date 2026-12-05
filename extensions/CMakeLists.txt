project(extensions)

file(GLOB SOURCE_FILES 
    "graphics/src/*.cpp"
    "extensions.cpp"
    "filter/filter.cpp"   # Ìí¼ÓÁËÂË¾µÄ£¿é
)

add_executable(extensions ${SOURCE_FILES})

# Á´½Ópa2d¾²Ì¬¿â
target_link_libraries(extensions PRIVATE pa2d)

target_include_directories(extensions PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/filter/include
    ${CMAKE_CURRENT_SOURCE_DIR}/compiler/include
)
# é?MSVC ç¼–è¯‘å™¨éœ€è¦æ˜¾å¼å¼€å?AVX2 æ‰èƒ½ä½¿ç”¨ _mm256_* / SVML ç›¸å…³ intrinsic
if(NOT MSVC)
    target_compile_options(extensions PRIVATE -mavx2 -mfma)
endif()
