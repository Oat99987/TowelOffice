qt_add_executable(towel-vector
  src/main.cpp
)

target_link_libraries(towel-vector PRIVATE towel_common_ui Qt6::Widgets Qt6::PrintSupport)
set_target_properties(towel-vector PROPERTIES WIN32_EXECUTABLE TRUE MACOSX_BUNDLE FALSE)
install(TARGETS towel-vector RUNTIME DESTINATION bin)
toweloffice_deploy_ffi(towel-vector)
