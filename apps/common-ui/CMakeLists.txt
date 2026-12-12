add_library(towel_common_ui STATIC
  src/theme.cpp
  src/app_window.cpp
  src/ffi.cpp
  src/icons.cpp
  src/ribbon.cpp
  include/towelcommon/app_window.h
  include/towelcommon/canvas_doc_window.h
  include/towelcommon/simple_doc_window.h
  include/towelcommon/slideshow_doc_window.h
  include/towelcommon/recent_files.h
  include/towelcommon/theme.h
  include/towelcommon/icons.h
  include/towelcommon/ribbon.h
  include/towelcommon/ffi.h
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
set_target_properties(towel_common_ui PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON)
