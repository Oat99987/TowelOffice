add_library(towel_common_ui STATIC
  src/theme.cpp
  src/app_window.cpp
  src/ffi.cpp
)

target_include_directories(towel_common_ui
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${TOWELOFFICE_FFI_INCLUDE_DIR}
)

target_link_libraries(towel_common_ui
  PUBLIC
    Qt6::Widgets
    Qt6::PrintSupport
    toweloffice_ffi
)

target_compile_features(towel_common_ui PUBLIC cxx_std_20)
