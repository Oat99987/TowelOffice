qt_add_executable(towel-writer
  src/main.cpp
)

target_link_libraries(towel-writer PRIVATE towel_common_ui Qt6::Widgets Qt6::PrintSupport)
set_target_properties(towel-writer PROPERTIES WIN32_EXECUTABLE TRUE MACOSX_BUNDLE FALSE)
install(TARGETS towel-writer RUNTIME DESTINATION bin)
toweloffice_deploy_ffi(towel-writer)
