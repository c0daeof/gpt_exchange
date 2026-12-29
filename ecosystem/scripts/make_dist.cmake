if(NOT DEFINED EXES OR NOT DEFINED SDL3_DLL OR NOT DEFINED DIST_DIR OR NOT DEFINED OBJDUMP)
    message(FATAL_ERROR "make_dist.cmake: missing required -D variables")
endif()

file(MAKE_DIRECTORY "${DIST_DIR}")

set(queue "")
foreach(EXE IN LISTS EXES)
    get_filename_component(EXE_NAME "${EXE}" NAME)
    file(COPY_FILE "${EXE}" "${DIST_DIR}/${EXE_NAME}" ONLY_IF_DIFFERENT)
    list(APPEND queue "${DIST_DIR}/${EXE_NAME}")
endforeach()

get_filename_component(SDL3_NAME "${SDL3_DLL}" NAME)
file(COPY_FILE "${SDL3_DLL}" "${DIST_DIR}/${SDL3_NAME}" ONLY_IF_DIFFERENT)
list(APPEND queue "${DIST_DIR}/${SDL3_NAME}")

function(get_imports bin out_var)
    execute_process(
        COMMAND "${OBJDUMP}" -p "${bin}"
        OUTPUT_VARIABLE dump
        RESULT_VARIABLE rc
        ERROR_VARIABLE err
    )
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "objdump failed on ${bin}: ${err}")
    endif()
    string(REGEX MATCHALL "DLL Name: [^\r\n]+" matches "${dump}")
    set(dlls "")
    foreach(m IN LISTS matches)
        string(REGEX REPLACE "DLL Name: " "" name "${m}")
        string(STRIP "${name}" name)
        list(APPEND dlls "${name}")
    endforeach()
    set(${out_var} "${dlls}" PARENT_SCOPE)
endfunction()

# Breadth-first closure: copy every non-system DLL that is imported.
set(seen "")

while(queue)
    list(POP_FRONT queue current)
    get_imports("${current}" imports)
    foreach(dll IN LISTS imports)
        string(TOLOWER "${dll}" key)
        if(key IN_LIST seen)
            continue()
        endif()
        list(APPEND seen "${key}")

        if(EXISTS "${DIST_DIR}/${dll}")
            list(APPEND queue "${DIST_DIR}/${dll}")
            continue()
        endif()

        set(found "")
        foreach(dir IN LISTS MINGW_DLL_DIRS)
            if(EXISTS "${dir}/${dll}")
                set(found "${dir}/${dll}")
                break()
            endif()
        endforeach()

        if(found)
            file(COPY_FILE "${found}" "${DIST_DIR}/${dll}" ONLY_IF_DIFFERENT)
            message(STATUS "dist: copied ${dll}")
            list(APPEND queue "${DIST_DIR}/${dll}")
        else()
            message(STATUS "dist: system DLL (not copied): ${dll}")
        endif()
    endforeach()
endwhile()
