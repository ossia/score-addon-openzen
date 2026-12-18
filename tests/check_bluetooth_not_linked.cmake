# Fails if PROGRAM needs libbluetooth to start. The other tests cannot tell:
# they only run where the loader found everything the program needs.
execute_process(COMMAND "${READELF}" -d "${PROGRAM}"
  OUTPUT_VARIABLE dynamic RESULT_VARIABLE result)
if(NOT result EQUAL 0 OR NOT dynamic MATCHES "NEEDED")
  message(FATAL_ERROR "Could not read what ${PROGRAM} needs (${result})")
endif()
if(dynamic MATCHES "NEEDED[^\n]*libbluetooth")
  message(FATAL_ERROR "${PROGRAM} needs libbluetooth to start:\n${dynamic}")
endif()
