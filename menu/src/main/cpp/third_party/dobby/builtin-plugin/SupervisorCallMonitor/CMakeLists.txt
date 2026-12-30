add_library(supervisor_call_monitor STATIC
  mach_system_call_log_handler.cc
  system_call_log_handler.cc
  supervisor_call_monitor.cc
  sensitive_api_monitor.cc
  misc_utility.cc
  )
target_link_libraries(supervisor_call_monitor
  misc_helper
  dobby
  )


include_directories(
  .
)

