execute_process(COMMAND "${RICC}" "${PROGRAM}"
                RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
file(READ "${EXPECTED}" expected)
if(NOT "${result}" STREQUAL "0" OR NOT "${output}" STREQUAL "${expected}")
    message(FATAL_ERROR "exit ${result}\n${errors}\nexpected:\n${expected}\ngot:\n${output}")
endif()
