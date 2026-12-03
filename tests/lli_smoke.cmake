# prunus-ով ստանում ենք IR, ապա lli-ով գործարկում այն։
if(NOT DEFINED PRUNUS OR NOT DEFINED LLI OR NOT DEFINED SOURCE OR NOT DEFINED OUTPUT)
    message(FATAL_ERROR "PRUNUS, LLI, SOURCE and OUTPUT must be defined")
endif()

execute_process(
    COMMAND "${PRUNUS}" "${SOURCE}"
    OUTPUT_FILE "${OUTPUT}"
    ERROR_VARIABLE compile_error
    RESULT_VARIABLE compile_result)

if(NOT compile_result EQUAL 0)
    message(FATAL_ERROR "prunus failed: ${compile_error}")
endif()

execute_process(
    COMMAND "${LLI}" "${OUTPUT}"
    ERROR_VARIABLE run_error
    RESULT_VARIABLE run_result)

if(NOT run_result EQUAL 0)
    message(FATAL_ERROR "lli failed: ${run_error}")
endif()
