if(NOT DEFINED EXE_NAMES OR NOT DEFINED DIST_DIR OR NOT DEFINED OBJDUMP)
    message(FATAL_ERROR "check_dist.cmake: missing required -D variables")
endif()

set(SYSTEM_DLLS
    kernel32.dll user32.dll gdi32.dll winmm.dll advapi32.dll shell32.dll
    ole32.dll oleaut32.dll setupapi.dll cfgmgr32.dll version.dll imm32.dll
    ws2_32.dll wininet.dll opengl32.dll msvcrt.dll ucrtbase.dll bcrypt.dll
    dbghelp.dll shlwapi.dll comdlg32.dll dwmapi.dll uxtheme.dll rpcrt4.dll
    secur32.dll bcryptprimitives.dll crypt32.dll wintrust.dll ntasn1.dll
    mswsock.dll iphlpapi.dll dnsapi.dll userenv.dll wtsapi32.dll powrprof.dll
    propsys.dll wldap32.dll clbcatq.dll comctl32.dll d2d1.dll d3d11.dll
    dxgi.dll oleacc.dll avrt.dll hid.dll ksuser.dll mfplat.dll mfreadwrite.dll
    mfcore.dll mfuuid.dll mf.dll wmcodecdspuuid.dll devobj.dll drvstore.dll
    dinput8.dll ntoskrnl.exe glu32.dll
)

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

set(queue "")
foreach(exe IN LISTS EXE_NAMES)
    if(NOT EXISTS "${DIST_DIR}/${exe}")
        message(FATAL_ERROR "dist/check: ${DIST_DIR}/${exe} not found")
    endif()
    list(APPEND queue "${DIST_DIR}/${exe}")
endforeach()

file(GLOB dist_files "${DIST_DIR}/*")
foreach(f IN LISTS dist_files)
    get_filename_component(ext "${f}" EXT)
    if(ext STREQUAL ".so")
        message(FATAL_ERROR "dist/check: Linux artifact found: ${f}")
    endif()
endforeach()

file(GLOB dist_exes "${DIST_DIR}/*.exe")
foreach(f IN LISTS dist_exes)
    get_filename_component(name "${f}" NAME)
    if(NOT name IN_LIST EXE_NAMES)
        message(FATAL_ERROR "dist/check: unexpected exe in dist/: ${name}")
    endif()
endforeach()

# Every imported DLL must either be a Windows system DLL or present in dist/.
set(checked "")
set(needed "")
while(queue)
    list(POP_FRONT queue current)
    get_imports("${current}" imports)
    foreach(dll IN LISTS imports)
        string(TOLOWER "${dll}" low)
        string(TOLOWER "${current}" cur_low)
        set(entry "${cur_low}->${low}")
        if(entry IN_LIST checked)
            continue()
        endif()
        list(APPEND checked "${entry}")
        if(low IN_LIST SYSTEM_DLLS OR low MATCHES "^api-ms-win-" OR low MATCHES "^ext-ms-win-")
            continue()
        endif()
        if(NOT EXISTS "${DIST_DIR}/${dll}")
            message(FATAL_ERROR "dist/check: missing DLL '${dll}' (imported by ${current})")
        endif()
        list(APPEND needed "${low}")
        list(APPEND queue "${DIST_DIR}/${dll}")
    endforeach()
endwhile()

# No extra DLLs in dist/ beyond the required closure.
file(GLOB dist_dlls "${DIST_DIR}/*.dll")
foreach(f IN LISTS dist_dlls)
    get_filename_component(name "${f}" NAME)
    string(TOLOWER "${name}" low)
    if(NOT low IN_LIST needed)
        message(FATAL_ERROR "dist/check: unexpected/unneeded DLL in dist/: ${name}")
    endif()
endforeach()

# No Linux paths baked into imports.
foreach(exe IN LISTS EXE_NAMES)
    execute_process(
        COMMAND "${OBJDUMP}" -p "${DIST_DIR}/${exe}"
        OUTPUT_VARIABLE dump
    )
    string(FIND "${dump}" "/usr/" pos_usr)
    string(FIND "${dump}" "/home/" pos_home)
    if(NOT pos_usr EQUAL -1 OR NOT pos_home EQUAL -1)
        message(FATAL_ERROR "dist/check: Linux path found in PE imports of ${exe}")
    endif()
endforeach()

file(GLOB final_files "${DIST_DIR}/*")
list(LENGTH final_files n)
message(STATUS "dist/check: OK (${n} files, ${EXE_NAMES} imports verified)")
