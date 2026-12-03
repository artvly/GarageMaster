# garage_app — исполняемый файл с интерфейсом на Qt Widgets.
qt_add_executable(garage_app
    main.cpp
    MainWindow.h
    MainWindow.cpp
    LoginDialog.h
    LoginDialog.cpp
    UsersView.h
    UsersView.cpp
    ClientsView.h
    ClientsView.cpp
    OrdersView.h
    OrdersView.cpp
    CatalogView.h
    CatalogView.cpp
    documents/OrderPrint.h
    documents/OrderPrint.cpp
    documents/ReportsView.h
    documents/ReportsView.cpp
    documents/CsvExporter.h
    documents/CsvExporter.cpp
)

qt_add_resources(garage_app "document_templates"
    PREFIX "/documents"
    BASE documents
    FILES documents/templates/order.html
)

qt_add_resources(garage_app "appearance"
    PREFIX "/appearance"
    BASE appearance
    FILES appearance/garage.qss
)

set_target_properties(garage_app PROPERTIES
    OUTPUT_NAME "GarageMaster"
    WIN32_EXECUTABLE ON   # без консольного окна в Windows
)

target_compile_definitions(garage_app PRIVATE
    PROJECT_VERSION_STRING="${PROJECT_VERSION}"
)

target_link_libraries(garage_app PRIVATE
    garage_core
    Qt6::Widgets
    Qt6::PrintSupport
)
