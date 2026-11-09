find_package(Qt6 REQUIRED COMPONENTS Test)

# gm_add_test(<имя> <исходник>) — отдельный исполняемый файл Qt Test + регистрация в CTest.
function(gm_add_test name source)
    qt_add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE garage_core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})

    # Windows ищет DLL в PATH, и чужие Qt6*.dll / libstdc++-6.dll (Quartus, MSYS и т. п.)
    # могут оказаться раньше нужных → «точка входа не найдена» (0xC0000139).
    # Ставим папку с DLL нашего Qt первой в PATH теста — тогда системный PATH не важен.
    # В этой же папке лежит runtime MinGW (libstdc++-6.dll, libgcc_s_seh-1.dll).
    if(WIN32)
        set_tests_properties(${name} PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
endfunction()

gm_add_test(tst_database      tst_database.cpp)
gm_add_test(tst_order_status  tst_order_status.cpp)
gm_add_test(tst_money         tst_money.cpp)
gm_add_test(tst_security      tst_security.cpp)
gm_add_test(tst_backup        tst_backup.cpp)
gm_add_test(tst_client_repository tst_client_repository.cpp)
