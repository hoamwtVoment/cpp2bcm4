execute_process(COMMAND "${COMPILER}" "${SOURCE}" --check RESULT_VARIABLE rc
                ERROR_VARIABLE diagnostic ENCODING UTF-8 TIMEOUT 15)
string(FIND "${diagnostic}" "${REASON}" pos)
if(NOT rc STREQUAL "1" OR pos LESS 0)
 message(FATAL_ERROR "Expected rejection for [${REASON}]; exit=${rc}: ${diagnostic}")
endif()
message(STATUS "${diagnostic}")
