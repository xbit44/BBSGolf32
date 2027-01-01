# Reject known incompatible dependencies even if a newer compiler adds them
# indirectly through the C++ runtime or a static library.
execute_process(COMMAND "${DUMPBIN}" /nologo /headers /imports "${IMAGE}"
  OUTPUT_VARIABLE pe RESULT_VARIABLE rc)
if(NOT rc EQUAL 0 OR NOT pe MATCHES "14C machine \\(x86\\)" OR
    NOT pe MATCHES "6\\.0[01] subsystem version" OR
    NOT pe MATCHES "KERNEL32\\.dll" OR NOT pe MATCHES "GetProcAddress")
  message(FATAL_ERROR "Expected a Win32 x86 console image for Windows 7 or earlier")
endif()
string(REGEX MATCHALL "(CreateFile2|CopyFile2|GetSystemTimePreciseAsFileTime|GetTempPath2[AW]|GetFileInformationByName|WaitOnAddress|WakeByAddress(All|Single)|GetThreadDescription|SetThreadDescription|GetOverlappedResultEx|GetCurrentThreadStackLimits|GetSystemTimeAdjustmentPrecise)" newer "${pe}")
if(newer)
  message(FATAL_ERROR "Imports unavailable on Windows 7 SP1: ${newer}. Use the VS 2022 v143 x86 toolchain.")
endif()
message(STATUS "Win32 check passed for ${IMAGE}")
