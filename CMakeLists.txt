cmake_minimum_required(VERSION 3.24)

project(notepadqq VERSION 2.2.3 LANGUAGES CXX)

include(GNUInstallDirs)

option(NQQ_BUILD_TESTS "Build Notepadqq tests" ON)
option(NQQ_ENABLE_ASAN "Enable AddressSanitizer" OFF)
option(NQQ_ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer" OFF)
option(NQQ_BUILD_SNAP "Build Notepadqq for Snap packaging" OFF)
option(NQQ_USE_MONACO "Use Monaco Editor instead of CodeMirror" OFF)
option(NQQ_WARNINGS_AS_ERRORS "Treat compiler warnings in Notepadqq's own code as errors" OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.4 REQUIRED COMPONENTS
    Core
    Core5Compat
    DBus
    Gui
    LinguistTools
    Network
    PrintSupport
    Svg
    Test
    WebChannel
    WebEngineWidgets
    WebSockets
    Widgets
)
find_package(PkgConfig REQUIRED)
pkg_check_modules(UCHARDET REQUIRED IMPORTED_TARGET uchardet)
pkg_check_modules(EDITORCONFIG REQUIRED IMPORTED_TARGET editorconfig)
pkg_check_modules(HUNSPELL REQUIRED IMPORTED_TARGET hunspell)

qt_standard_project_setup(REQUIRES 6.4)

set(NQQ_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(NQQ_UI_DIR "${NQQ_ROOT_DIR}/src/ui")
set(NQQ_TRANSLATIONS_DIR "${NQQ_ROOT_DIR}/src/translations")
set(NQQ_SUPPORT_DIR "${NQQ_ROOT_DIR}/support_files")
set(NQQ_STAGED_APPDATA_DIR "${CMAKE_CURRENT_BINARY_DIR}/appdata")

set(NQQ_APP_SOURCES
    src/ui/main.cpp
    src/ui/mainwindow.cpp
    src/ui/documentcontroller.cpp
    src/ui/editoruicontroller.cpp
    src/ui/windowuicontroller.cpp
    src/ui/topeditorcontainer.cpp
    src/ui/editortabwidget.cpp
    src/ui/docengine.cpp
    src/ui/frmabout.cpp
    src/ui/notepadqq.cpp
    src/ui/frmpreferences.cpp
    src/ui/iconprovider.cpp
    src/ui/EditorNS/editor.cpp
    src/ui/EditorNS/asyncrequesttracker.cpp
    src/ui/EditorNS/deferredpagestate.cpp
    src/ui/EditorNS/valueblocks.cpp
    src/ui/largefiledocument.cpp
    src/ui/mixedutf8.cpp
    src/ui/largefileview.cpp
    src/ui/columnrulers.cpp
    src/ui/documentformatter.cpp
    src/ui/editorconfig.cpp
    src/ui/spellchecker.cpp
    src/ui/macro.cpp
    src/ui/macrocontroller.cpp
    src/ui/EditorNS/bannerfilechanged.cpp
    src/ui/EditorNS/bannerbasicmessage.cpp
    src/ui/EditorNS/editorpagewatch.cpp
    src/ui/EditorNS/bannerfileremoved.cpp
    src/ui/EditorNS/customqwebview.cpp
    src/ui/EditorNS/editorpage.cpp
    src/ui/EditorNS/languageservice.cpp
    src/ui/clickablelabel.cpp
    src/ui/frmencodingchooser.cpp
    src/ui/EditorNS/bannerindentationdetected.cpp
    src/ui/frmindentationmode.cpp
    src/ui/shutdownguard.cpp
    src/ui/singleapplication.cpp
    src/ui/dbusactivation.cpp
    src/ui/localcommunication.cpp
    src/ui/Search/frmsearchreplace.cpp
    src/ui/Search/searchstring.cpp
    src/ui/Search/searchhelpers.cpp
    src/ui/Search/advancedsearchdock.cpp
    src/ui/Extensions/extension.cpp
    src/ui/Extensions/extensionproblems.cpp
    src/ui/Extensions/runtimeversion.cpp
    src/ui/frmlinenumberchooser.cpp
    src/ui/Extensions/extensionsserver.cpp
    src/ui/Extensions/Stubs/stub.cpp
    src/ui/Extensions/runtimesupport.cpp
    src/ui/Extensions/Stubs/windowstub.cpp
    src/ui/Extensions/Stubs/notepadqqstub.cpp
    src/ui/Extensions/Stubs/editorstub.cpp
    src/ui/Extensions/extensionsloader.cpp
    src/ui/globals.cpp
    src/ui/Extensions/Stubs/menuitemstub.cpp
    src/ui/Extensions/installextension.cpp
    src/ui/keygrabber.cpp
    src/ui/Sessions/sessions.cpp
    src/ui/Sessions/persistentcache.cpp
    src/ui/nqqsettings.cpp
    src/ui/nqqfiledialog.cpp
    src/ui/nqqrun.cpp
    src/ui/printoutput.cpp
    src/ui/printportal.cpp
    src/ui/Search/filesearcher.cpp
    src/ui/Search/filereplacer.cpp
    src/ui/Search/searchobjects.cpp
    src/ui/Search/searchinstance.cpp
    src/ui/localsockethelpers.cpp
    src/ui/commandlineopenruntime.cpp
    src/ui/uithemepalette.cpp
    src/ui/Sessions/backupservice.cpp
    src/ui/svgiconengine.cpp
)

set(NQQ_APP_HEADERS
    src/ui/include/mainwindow.h
    src/ui/include/documentcontroller.h
    src/ui/include/editoruicontroller.h
    src/ui/include/windowuicontroller.h
    src/ui/include/topeditorcontainer.h
    src/ui/include/editortabwidget.h
    src/ui/include/docengine.h
    src/ui/include/frmabout.h
    src/ui/include/notepadqq.h
    src/ui/include/frmpreferences.h
    src/ui/include/iconprovider.h
    src/ui/include/EditorNS/editor.h
    src/ui/include/EditorNS/asyncrequesttracker.h
    src/ui/include/EditorNS/deferredpagestate.h
    src/ui/include/EditorNS/valueblocks.h
    src/ui/include/largefiledocument.h
    src/ui/include/mixedutf8.h
    src/ui/include/largefileview.h
    src/ui/include/columnrulers.h
    src/ui/include/documentformatter.h
    src/ui/include/editorconfig.h
    src/ui/include/spellchecker.h
    src/ui/include/macro.h
    src/ui/include/macrocontroller.h
    src/ui/include/EditorNS/bannerfilechanged.h
    src/ui/include/EditorNS/bannerbasicmessage.h
    src/ui/include/EditorNS/editorpagewatch.h
    src/ui/include/EditorNS/bannerfileremoved.h
    src/ui/include/EditorNS/customqwebview.h
    src/ui/include/EditorNS/editorpage.h
    src/ui/include/clickablelabel.h
    src/ui/include/frmencodingchooser.h
    src/ui/include/EditorNS/bannerindentationdetected.h
    src/ui/include/EditorNS/languageservice.h
    src/ui/include/frmindentationmode.h
    src/ui/include/shutdownguard.h
    src/ui/include/singleapplication.h
    src/ui/include/dbusactivation.h
    src/ui/include/localcommunication.h
    src/ui/include/Search/frmsearchreplace.h
    src/ui/include/Search/advancedsearchdock.h
    src/ui/include/Search/searchhelpers.h
    src/ui/include/Search/searchstring.h
    src/ui/include/Extensions/extension.h
    src/ui/include/Extensions/extensionproblems.h
    src/ui/include/Extensions/runtimeversion.h
    src/ui/include/frmlinenumberchooser.h
    src/ui/include/Extensions/extensionsserver.h
    src/ui/include/Extensions/Stubs/stub.h
    src/ui/include/Extensions/runtimesupport.h
    src/ui/include/Extensions/Stubs/windowstub.h
    src/ui/include/Extensions/Stubs/notepadqqstub.h
    src/ui/include/Extensions/Stubs/editorstub.h
    src/ui/include/Extensions/extensionsloader.h
    src/ui/include/globals.h
    src/ui/include/Extensions/Stubs/menuitemstub.h
    src/ui/include/Extensions/installextension.h
    src/ui/include/keygrabber.h
    src/ui/include/Sessions/sessions.h
    src/ui/include/Sessions/persistentcache.h
    src/ui/include/nqqsettings.h
    src/ui/include/nqqfiledialog.h
    src/ui/include/nqqrun.h
    src/ui/include/printoutput.h
    src/ui/include/printportal.h
    src/ui/include/Search/filesearcher.h
    src/ui/include/Search/searchobjects.h
    src/ui/include/Search/filereplacer.h
    src/ui/include/Search/searchinstance.h
    src/ui/include/localsockethelpers.h
    src/ui/include/commandlineopenruntime.h
    src/ui/include/uithemepalette.h
    src/ui/include/Sessions/backupservice.h
    src/ui/include/svgiconengine.h
)

set(NQQ_APP_FORMS
    src/ui/mainwindow.ui
    src/ui/frmabout.ui
    src/ui/frmpreferences.ui
    src/ui/frmencodingchooser.ui
    src/ui/frmindentationmode.ui
    src/ui/Search/dlgsearching.ui
    src/ui/Search/frmsearchreplace.ui
    src/ui/frmlinenumberchooser.ui
    src/ui/Extensions/installextension.ui
)

set(NQQ_TS_FILES
    src/translations/notepadqq_de.ts
    src/translations/notepadqq_en.ts
    src/translations/notepadqq_es.ts
    src/translations/notepadqq_fr.ts
    src/translations/notepadqq_hu.ts
    src/translations/notepadqq_it.ts
    src/translations/notepadqq_ja.ts
    src/translations/notepadqq_nl.ts
    src/translations/notepadqq_pl.ts
    src/translations/notepadqq_pt.ts
    src/translations/notepadqq_ru.ts
    src/translations/notepadqq_sl.ts
    src/translations/notepadqq_sv.ts
    src/translations/notepadqq_uk.ts
    src/translations/notepadqq_zh.ts
)

qt_add_translation(NQQ_QM_FILES ${NQQ_TS_FILES})

file(READ "${NQQ_UI_DIR}/resources.qrc" NQQ_ICONS_QRC)
string(FIND "${NQQ_ICONS_QRC}" "    <qresource prefix=\"/translations\">" NQQ_TRANSLATIONS_QRC_POS)
if(NQQ_TRANSLATIONS_QRC_POS GREATER -1)
    string(SUBSTRING "${NQQ_ICONS_QRC}" 0 ${NQQ_TRANSLATIONS_QRC_POS} NQQ_ICONS_QRC)
    string(APPEND NQQ_ICONS_QRC "</RCC>\n")
endif()
string(REPLACE ">icons/" ">${NQQ_UI_DIR}/icons/" NQQ_ICONS_QRC "${NQQ_ICONS_QRC}")
set(NQQ_GENERATED_ICONS_QRC "${CMAKE_CURRENT_BINARY_DIR}/notepadqq-icons.qrc")
file(WRITE "${NQQ_GENERATED_ICONS_QRC}" "${NQQ_ICONS_QRC}")

set(NQQ_TRANSLATIONS_QRC "${CMAKE_CURRENT_BINARY_DIR}/notepadqq-translations.qrc")
file(WRITE "${NQQ_TRANSLATIONS_QRC}" "<RCC>\n    <qresource prefix=\"/translations\">\n")
foreach(NQQ_QM_FILE IN LISTS NQQ_QM_FILES)
    get_filename_component(NQQ_QM_NAME "${NQQ_QM_FILE}" NAME)
    file(APPEND "${NQQ_TRANSLATIONS_QRC}" "        <file alias=\"${NQQ_QM_NAME}\">${NQQ_QM_FILE}</file>\n")
endforeach()
file(APPEND "${NQQ_TRANSLATIONS_QRC}" "    </qresource>\n</RCC>\n")

# Compiler warnings for Notepadqq's own code. The third-party headers in src/ui/libs are SYSTEM includes and
# stay quiet. GCC and Clang each find problems the other one misses, so both get some extra warnings.
# GCC's plain -Wshadow also flags every local named "data" in a widget, because QWidget has a member of that
# name; -Wshadow=local keeps the cases that can actually be confused.
set(NQQ_WARNINGS_COMMON
    -Wall -Wextra -Wnon-virtual-dtor -Woverloaded-virtual -Wimplicit-fallthrough -Wold-style-cast)
set(NQQ_WARNINGS_GCC
    -Wshadow=local -Wduplicated-cond -Wduplicated-branches -Wlogical-op -Wnull-dereference)
set(NQQ_WARNINGS_CLANG
    -Wshadow -Wshorten-64-to-32 -Winconsistent-missing-override -Wunused-lambda-capture)

function(nqq_enable_warnings target)
    target_compile_options(${target} PRIVATE
        "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:${NQQ_WARNINGS_COMMON}>"
        "$<$<CXX_COMPILER_ID:GNU>:${NQQ_WARNINGS_GCC}>"
        "$<$<CXX_COMPILER_ID:Clang,AppleClang>:${NQQ_WARNINGS_CLANG}>"
    )
    if(NQQ_WARNINGS_AS_ERRORS)
        target_compile_options(${target} PRIVATE "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Werror>")
    endif()
endfunction()

set(NQQ_TARGET_NAME notepadqq)

qt_add_executable(${NQQ_TARGET_NAME} MACOSX_BUNDLE
    ${NQQ_APP_SOURCES}
    ${NQQ_APP_HEADERS}
    ${NQQ_APP_FORMS}
    ${NQQ_GENERATED_ICONS_QRC}
    ${NQQ_TRANSLATIONS_QRC}
)

add_custom_target(notepadqq_translations DEPENDS ${NQQ_QM_FILES})
add_dependencies(${NQQ_TARGET_NAME} notepadqq_translations)

target_include_directories(${NQQ_TARGET_NAME} PRIVATE
    src/ui
    src/ui/include
)
target_include_directories(${NQQ_TARGET_NAME} SYSTEM PRIVATE
    src/ui/libs/qtpromise/include
    src/ui/libs/qtpromise/src
)

if(NQQ_BUILD_SNAP)
    target_compile_definitions(${NQQ_TARGET_NAME} PRIVATE BUILD_SNAP)
endif()

if(NQQ_USE_MONACO)
    target_compile_definitions(${NQQ_TARGET_NAME} PRIVATE NQQ_USE_MONACO)
endif()

set(NQQ_MAKE_MONACO_ARGS "")
if(NQQ_USE_MONACO)
    set(NQQ_MAKE_MONACO_ARGS "USE_MONACO=1")
endif()

set_target_properties(${NQQ_TARGET_NAME} PROPERTIES
    AUTOUIC_SEARCH_PATHS "${NQQ_UI_DIR};${NQQ_UI_DIR}/Search;${NQQ_UI_DIR}/Extensions"
)

target_compile_definitions(${NQQ_TARGET_NAME} PRIVATE QT_NO_URL_CAST_FROM_STRING)

nqq_enable_warnings(${NQQ_TARGET_NAME})
target_compile_options(${NQQ_TARGET_NAME} PRIVATE
    # Workaround for upstream qtpromise bug (v0.7.0): qpromise_p.h forward-declares
    # QPromiseConversionException but never includes qpromiseexceptions.h where it's
    # defined. This causes "invalid use of incomplete type" when thrown at line 593.
    -include qtpromise/qpromiseexceptions.h
)

target_link_libraries(${NQQ_TARGET_NAME} PRIVATE
    Qt6::Core
    Qt6::Core5Compat
    Qt6::DBus
    Qt6::Gui
    Qt6::Network
    Qt6::PrintSupport
    Qt6::Svg
    Qt6::WebChannel
    Qt6::WebEngineWidgets
    Qt6::WebSockets
    Qt6::Widgets
    PkgConfig::UCHARDET
    PkgConfig::EDITORCONFIG
    PkgConfig::HUNSPELL
)

if(APPLE)
    target_sources(${NQQ_TARGET_NAME} PRIVATE images/notepadqq.icns)
    set_source_files_properties(images/notepadqq.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(${NQQ_TARGET_NAME} PROPERTIES MACOSX_BUNDLE_ICON_FILE notepadqq.icns)
endif()

set(NQQ_SANITIZER_FLAGS "")
if(NQQ_ENABLE_ASAN)
    list(APPEND NQQ_SANITIZER_FLAGS -fsanitize=address -fno-omit-frame-pointer)
endif()
if(NQQ_ENABLE_UBSAN)
    # Without -fno-sanitize-recover, UBSan only prints a report and the test still passes.
    list(APPEND NQQ_SANITIZER_FLAGS -fsanitize=undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
endif()

# The test executables compile the application sources themselves, so they need the flags as well;
# otherwise the sanitizer presets run uninstrumented tests.
function(nqq_enable_sanitizers target)
    if(NQQ_SANITIZER_FLAGS)
        target_compile_options(${target} PRIVATE ${NQQ_SANITIZER_FLAGS})
        target_link_options(${target} PRIVATE ${NQQ_SANITIZER_FLAGS})
    endif()
endfunction()

nqq_enable_sanitizers(${NQQ_TARGET_NAME})

find_program(NQQ_MAKE_EXECUTABLE NAMES gmake make)
if(NQQ_MAKE_EXECUTABLE)
    if(APPLE)
        add_custom_command(TARGET ${NQQ_TARGET_NAME} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "$<TARGET_BUNDLE_CONTENT_DIR:${NQQ_TARGET_NAME}>/Resources/editor"
            COMMAND "${NQQ_MAKE_EXECUTABLE}" DESTDIR="$<TARGET_BUNDLE_CONTENT_DIR:${NQQ_TARGET_NAME}>/Resources/editor" ${NQQ_MAKE_MONACO_ARGS}
            WORKING_DIRECTORY "${NQQ_ROOT_DIR}/src/editor"
            COMMENT "Staging editor assets in app bundle"
            VERBATIM
        )
        add_custom_command(TARGET ${NQQ_TARGET_NAME} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "$<TARGET_BUNDLE_CONTENT_DIR:${NQQ_TARGET_NAME}>/Resources/extension_tools"
            COMMAND "${NQQ_MAKE_EXECUTABLE}" DESTDIR="$<TARGET_BUNDLE_CONTENT_DIR:${NQQ_TARGET_NAME}>/Resources/extension_tools"
            WORKING_DIRECTORY "${NQQ_ROOT_DIR}/src/extension_tools"
            COMMENT "Staging extension tools in app bundle"
            VERBATIM
        )
    else()
        add_custom_target(notepadqq_editor_assets ALL
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${NQQ_STAGED_APPDATA_DIR}/editor"
            COMMAND "${NQQ_MAKE_EXECUTABLE}" DESTDIR="${NQQ_STAGED_APPDATA_DIR}/editor" ${NQQ_MAKE_MONACO_ARGS}
            WORKING_DIRECTORY "${NQQ_ROOT_DIR}/src/editor"
            COMMENT "Staging editor assets"
            VERBATIM
        )
        add_custom_target(notepadqq_extension_tools ALL
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${NQQ_STAGED_APPDATA_DIR}/extension_tools"
            COMMAND "${NQQ_MAKE_EXECUTABLE}" DESTDIR="${NQQ_STAGED_APPDATA_DIR}/extension_tools"
            WORKING_DIRECTORY "${NQQ_ROOT_DIR}/src/extension_tools"
            COMMENT "Staging extension tools"
            VERBATIM
        )
        add_dependencies(${NQQ_TARGET_NAME} notepadqq_editor_assets notepadqq_extension_tools)
    endif()
else()
    message(WARNING "Could not find make/gmake; editor and extension tool assets will not be staged")
endif()

# Saving as root on Unix systems but macOS: a small helper that pkexec runs under Notepadqq's own polkit action, so that
# the authentication dialog says that Notepadqq wants to save a file. Without an installed helper, Notepadqq falls back
# to running cp through pkexec.
if(UNIX AND NOT APPLE)
    set(NQQ_SAVE_AS_ROOT_HELPER "${CMAKE_INSTALL_FULL_LIBEXECDIR}/notepadqq/notepadqq-save-as-root")
    add_executable(notepadqq-save-as-root src/save-as-root/notepadqq-save-as-root.cpp)
    set_target_properties(notepadqq-save-as-root PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    nqq_enable_warnings(notepadqq-save-as-root)
    nqq_enable_sanitizers(notepadqq-save-as-root)
    target_compile_definitions(${NQQ_TARGET_NAME} PRIVATE NQQ_SAVE_AS_ROOT_HELPER="${NQQ_SAVE_AS_ROOT_HELPER}")
    configure_file("${NQQ_SUPPORT_DIR}/polkit/com.notepadqq.Notepadqq.policy.in"
        "${CMAKE_CURRENT_BINARY_DIR}/com.notepadqq.Notepadqq.policy" @ONLY)
endif()

if(NQQ_BUILD_TESTS)
    enable_testing()

    set(NQQ_UI_TEST_SOURCES ${NQQ_APP_SOURCES})
    list(REMOVE_ITEM NQQ_UI_TEST_SOURCES src/ui/main.cpp)
    qt_add_executable(ui-tests
        src/ui-tests/tst_notepadqqtest.cpp
        ${NQQ_UI_TEST_SOURCES}
        ${NQQ_APP_HEADERS}
        ${NQQ_APP_FORMS}
        ${NQQ_GENERATED_ICONS_QRC}
        ${NQQ_TRANSLATIONS_QRC}
    )
    if(APPLE)
        set_target_properties(ui-tests PROPERTIES MACOSX_BUNDLE TRUE)
    endif()
    set_target_properties(ui-tests PROPERTIES
        AUTOUIC_SEARCH_PATHS "${NQQ_UI_DIR};${NQQ_UI_DIR}/Search;${NQQ_UI_DIR}/Extensions"
    )
    target_include_directories(ui-tests PRIVATE
        src/ui
        src/ui/include
    )
    target_include_directories(ui-tests SYSTEM PRIVATE
        src/ui/libs/qtpromise/include
        src/ui/libs/qtpromise/src
    )
    target_link_libraries(ui-tests PRIVATE
        Qt6::Core
        Qt6::Core5Compat
        Qt6::DBus
        Qt6::Gui
        Qt6::Network
        Qt6::PrintSupport
        Qt6::Svg
        Qt6::Test
        Qt6::WebChannel
        Qt6::WebEngineWidgets
        Qt6::WebSockets
        Qt6::Widgets
        PkgConfig::UCHARDET
        PkgConfig::EDITORCONFIG
        PkgConfig::HUNSPELL
    )

    nqq_enable_warnings(ui-tests)
    # Workaround for upstream qtpromise bug (v0.7.0): qpromise_p.h forward-declares
    # QPromiseConversionException but never includes qpromiseexceptions.h where it's
    # defined. This causes "invalid use of incomplete type" when thrown at line 593.
    target_compile_options(ui-tests PRIVATE
        -include qtpromise/qpromiseexceptions.h
    )
    target_compile_definitions(ui-tests PRIVATE QT_NO_URL_CAST_FROM_STRING)
    if(NQQ_USE_MONACO)
        target_compile_definitions(ui-tests PRIVATE NQQ_USE_MONACO)
    endif()
    if(NQQ_MAKE_EXECUTABLE)
        if(APPLE)
            add_custom_command(TARGET ui-tests POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E rm -rf "$<TARGET_BUNDLE_CONTENT_DIR:ui-tests>/Resources/editor"
                COMMAND "${NQQ_MAKE_EXECUTABLE}" DESTDIR="$<TARGET_BUNDLE_CONTENT_DIR:ui-tests>/Resources/editor" ${NQQ_MAKE_MONACO_ARGS}
                WORKING_DIRECTORY "${NQQ_ROOT_DIR}/src/editor"
                COMMENT "Staging editor assets for UI tests"
                VERBATIM
            )
        else()
            add_custom_command(TARGET ui-tests POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E rm -rf "${NQQ_STAGED_APPDATA_DIR}/editor"
                COMMAND "${NQQ_MAKE_EXECUTABLE}" DESTDIR="${NQQ_STAGED_APPDATA_DIR}/editor" ${NQQ_MAKE_MONACO_ARGS}
                WORKING_DIRECTORY "${NQQ_ROOT_DIR}/src/editor"
                COMMENT "Staging editor assets for UI tests"
                VERBATIM
            )
        endif()
    endif()
    nqq_enable_sanitizers(ui-tests)
    add_test(NAME ui-tests COMMAND ui-tests)
    set_tests_properties(ui-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTWEBENGINE_DISABLE_SANDBOX=1"
    )

    qt_add_executable(cpp-correctness-tests
        src/ui-tests/tst_cppcorrectness.cpp
        src/ui/EditorNS/asyncrequesttracker.cpp
        src/ui/include/EditorNS/asyncrequesttracker.h
        src/ui/EditorNS/deferredpagestate.cpp
        src/ui/include/EditorNS/deferredpagestate.h
        src/ui/EditorNS/valueblocks.cpp
        src/ui/include/EditorNS/valueblocks.h
        src/ui/largefiledocument.cpp
        src/ui/mixedutf8.cpp
        src/ui/include/largefiledocument.h
        src/ui/include/mixedutf8.h
        src/ui/columnrulers.cpp
        src/ui/include/columnrulers.h
        src/ui/documentformatter.cpp
        src/ui/include/documentformatter.h
        src/ui/editorconfig.cpp
        src/ui/include/editorconfig.h
        src/ui/spellchecker.cpp
        src/ui/include/spellchecker.h
        src/ui/macro.cpp
        src/ui/include/macro.h
        src/ui/EditorNS/editorpagewatch.cpp
        src/ui/include/EditorNS/editorpagewatch.h
        src/ui/Search/filesearcher.cpp
        src/ui/include/Search/filesearcher.h
        src/ui/Search/filereplacer.cpp
        src/ui/include/Search/filereplacer.h
        src/ui/Search/searchhelpers.cpp
        src/ui/Search/searchobjects.cpp
        src/ui/Search/searchstring.cpp
        src/ui/dbusactivation.cpp
        src/ui/include/dbusactivation.h
        src/ui/localsockethelpers.cpp
        src/ui/include/localsockethelpers.h
        src/ui/localcommunication.cpp
        src/ui/include/localcommunication.h
        src/ui/printoutput.cpp
        src/ui/include/printoutput.h
        src/ui/printportal.cpp
        src/ui/include/printportal.h
        src/ui/commandlineopenruntime.cpp
        src/ui/include/commandlineopenruntime.h
        src/ui/uithemepalette.cpp
        src/ui/include/uithemepalette.h
        src/ui/Extensions/extension.cpp
        src/ui/include/Extensions/extension.h
        src/ui/Extensions/extensionproblems.cpp
        src/ui/include/Extensions/extensionproblems.h
        src/ui/Extensions/runtimeversion.cpp
        src/ui/include/Extensions/runtimeversion.h
    )
    target_include_directories(cpp-correctness-tests PRIVATE
        src/ui
        src/ui/include
    )
    target_include_directories(cpp-correctness-tests SYSTEM PRIVATE
        src/ui/libs/qtpromise/include
        src/ui/libs/qtpromise/src
    )
    target_link_libraries(cpp-correctness-tests PRIVATE
        Qt6::Core
        Qt6::Core5Compat
        Qt6::DBus
        Qt6::Gui
        Qt6::Network
        Qt6::PrintSupport
        Qt6::Svg
        Qt6::Test
        Qt6::WebChannel
        Qt6::WebEngineWidgets
        Qt6::WebSockets
        Qt6::Widgets
        PkgConfig::UCHARDET
        PkgConfig::EDITORCONFIG
        PkgConfig::HUNSPELL
    )
    nqq_enable_warnings(cpp-correctness-tests)
    target_compile_options(cpp-correctness-tests PRIVATE
        -include qtpromise/qpromiseexceptions.h
    )
    target_compile_definitions(cpp-correctness-tests PRIVATE NQQ_CPP_CORRECTNESS_TESTS)
    nqq_enable_sanitizers(cpp-correctness-tests)
    add_test(NAME cpp-correctness-tests COMMAND cpp-correctness-tests)

    # The snap's launcher decides whether Chromium's sandbox can run; it knows Linux architectures only.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_program(NQQ_BASH_EXECUTABLE bash)
        if(NQQ_BASH_EXECUTABLE)
            add_test(NAME snap-launch-tests
                COMMAND "${NQQ_BASH_EXECUTABLE}" "${NQQ_ROOT_DIR}/src/ui-tests/snap-launch-test.sh"
                    "${NQQ_ROOT_DIR}/snap/local/notepadqq-launch.sh")
        endif()
    endif()

    # The extension tools run on the Node.js the user configures; test them when Node.js is available.
    find_program(NQQ_NODE_EXECUTABLE NAMES node nodejs)
    if(NQQ_NODE_EXECUTABLE)
        add_test(NAME extension-tools-tests
            COMMAND "${NQQ_NODE_EXECUTABLE}" --test "${NQQ_ROOT_DIR}/src/extension_tools/test/extension-tools.test.js"
        )
    endif()

    # The tests run the helper from the build tree; the UI tests save through it with a stand-in for pkexec.
    if(UNIX AND NOT APPLE)
        add_dependencies(ui-tests notepadqq-save-as-root)
        add_dependencies(cpp-correctness-tests notepadqq-save-as-root)
        target_compile_definitions(ui-tests PRIVATE
            NQQ_SAVE_AS_ROOT_HELPER="$<TARGET_FILE:notepadqq-save-as-root>")
        target_compile_definitions(cpp-correctness-tests PRIVATE
            NQQ_SAVE_AS_ROOT_HELPER="$<TARGET_FILE:notepadqq-save-as-root>")
    endif()
endif()

if(APPLE)
    install(TARGETS ${NQQ_TARGET_NAME}
        BUNDLE DESTINATION .
    )
else()
    install(TARGETS ${NQQ_TARGET_NAME}
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
endif()

if(UNIX AND NOT APPLE)
    install(DIRECTORY "${NQQ_STAGED_APPDATA_DIR}/editor" "${NQQ_STAGED_APPDATA_DIR}/extension_tools"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/notepadqq"
    )
    install(TARGETS notepadqq-save-as-root
        RUNTIME DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}/notepadqq"
    )
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/com.notepadqq.Notepadqq.policy"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/polkit-1/actions"
    )
    install(FILES "${NQQ_SUPPORT_DIR}/shortcuts/notepadqq.desktop"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/applications"
    )
    install(FILES "${NQQ_SUPPORT_DIR}/com.notepadqq.Notepadqq.metainfo.xml"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo"
    )
    install(FILES "${NQQ_SUPPORT_DIR}/manpage/notepadqq.1"
        DESTINATION "${CMAKE_INSTALL_MANDIR}/man1"
    )

    foreach(NQQ_ICON_SIZE 16 22 24 32 48 64 96 128 256 512)
        install(FILES "${NQQ_SUPPORT_DIR}/icons/hicolor/${NQQ_ICON_SIZE}x${NQQ_ICON_SIZE}/apps/notepadqq.png"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${NQQ_ICON_SIZE}x${NQQ_ICON_SIZE}/apps"
        )
    endforeach()
    install(FILES "${NQQ_SUPPORT_DIR}/icons/hicolor/scalable/apps/notepadqq.svg"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps"
    )
endif()

# Distribution packages: `cpack -G DEB` on Debian/Ubuntu, `cpack -G RPM` on Fedora/openSUSE, each built on the
# distribution it is for. The package tools find the library dependencies themselves.
if(UNIX AND NOT APPLE)
    set(CPACK_PACKAGE_NAME "notepadqq")
    set(CPACK_PACKAGE_VENDOR "Notepadqq")
    set(CPACK_PACKAGE_CONTACT "Notepadqq <https://github.com/alpham8/notepadqq/issues>")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Text editor for developers")
    string(CONCAT CPACK_PACKAGE_DESCRIPTION
        "Notepadqq is a text editor for developers with syntax highlighting for more than 100 languages, "
        "search and replace across files, multiple selections and fast handling of large files.")
    set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/alpham8/notepadqq")
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/COPYING")
    set(CPACK_STRIP_FILES ON)

    set(CPACK_DEBIAN_PACKAGE_SECTION "editors")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "pkexec")
    set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")

    set(CPACK_RPM_PACKAGE_LICENSE "GPL-3.0-or-later")
    set(CPACK_RPM_PACKAGE_GROUP "Productivity/Text/Editors")
    set(CPACK_RPM_PACKAGE_URL "${CPACK_PACKAGE_HOMEPAGE_URL}")
    set(CPACK_RPM_PACKAGE_AUTOREQ ON)
    set(CPACK_RPM_FILE_NAME "RPM-DEFAULT")
    # Directories that the system's packages own; claiming them would conflict with those packages.
    set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
        "${CMAKE_INSTALL_PREFIX}/libexec"
        "${CMAKE_INSTALL_PREFIX}/share/applications"
        "${CMAKE_INSTALL_PREFIX}/share/icons"
        "${CMAKE_INSTALL_PREFIX}/share/icons/hicolor"
        "${CMAKE_INSTALL_PREFIX}/share/man"
        "${CMAKE_INSTALL_PREFIX}/share/man/man1"
        "${CMAKE_INSTALL_PREFIX}/share/metainfo"
        "${CMAKE_INSTALL_PREFIX}/share/polkit-1"
        "${CMAKE_INSTALL_PREFIX}/share/polkit-1/actions"
    )
    foreach(NQQ_ICON_SIZE 16x16 22x22 24x24 32x32 48x48 64x64 96x96 128x128 256x256 512x512 scalable)
        set(NQQ_ICON_DIR "${CMAKE_INSTALL_PREFIX}/share/icons/hicolor/${NQQ_ICON_SIZE}")
        list(APPEND CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION "${NQQ_ICON_DIR}" "${NQQ_ICON_DIR}/apps")
    endforeach()

    include(CPack)
endif()

if(NOT TARGET uninstall)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake_uninstall.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake"
        @ONLY
    )

    add_custom_target(uninstall
        COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake
        COMMENT "Uninstalling Notepadqq"
        VERBATIM
    )
endif()
