execute_process(COMMAND "${CHECK}" "diagnostics/ub_demo.bcm4" --input 1
                RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error
                ENCODING UTF-8 TIMEOUT 30)
string(STRIP "${error}" diagnostic)
if(NOT status STREQUAL "2" OR NOT output STREQUAL "" OR
   NOT diagnostic STREQUAL "STOP UB 16:30 整数除零或取模零")
 message(FATAL_ERROR "Expected a diagnostic stop; exit ${status}, out=[${output}], err=[${error}]")
endif()
