cmake_minimum_required (VERSION 3.25)

project (calculisto_uri
    VERSION 0.0.0
    DESCRIPTION "Parsing and resolution of URI references (RFC 3986)"
    LANGUAGES CXX
)

include (GNUInstallDirs)

# The library: header-only.
add_library (calculisto_uri INTERFACE)
add_library (calculisto::uri ALIAS calculisto_uri)
set_target_properties (calculisto_uri PROPERTIES EXPORT_NAME uri)
target_include_directories (calculisto_uri INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_features (calculisto_uri INTERFACE cxx_std_20)

# Installation, for use with find_package (calculisto_uri): by default only
# when this is the main project, not when it is used by another one
# (add_subdirectory, FetchContent).
option (CALCULISTO_URI_INSTALL
    "Generate the installation rules"
    ${PROJECT_IS_TOP_LEVEL}
)

# PEGTL, which parses the URIs: the installed one if its version is
# compatible, otherwise downloaded. PEGTL always generates its installation
# rules, so a downloaded one is installed with uri. Its headers are system
# headers, as those of an installed one: the warnings of the tests are ours.
include (FetchContent)
FetchContent_Declare (pegtl
    GIT_REPOSITORY https://github.com/taocpp/PEGTL.git
    GIT_TAG        3.2.9
    GIT_SHALLOW    TRUE
    SYSTEM
    FIND_PACKAGE_ARGS 3.2
)
FetchContent_MakeAvailable (pegtl)
target_link_libraries (calculisto_uri INTERFACE taocpp::pegtl)

if (CALCULISTO_URI_INSTALL)
    include (CMakePackageConfigHelpers)
    # Header-only, so independent of the architecture: under share/.
    set (config_directory "${CMAKE_INSTALL_DATADIR}/cmake/calculisto_uri")
    install (TARGETS calculisto_uri EXPORT calculisto_uri_targets)
    install (DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install (EXPORT calculisto_uri_targets
        NAMESPACE calculisto::
        FILE calculisto_uriTargets.cmake
        DESTINATION "${config_directory}"
    )
    configure_package_config_file (
        cmake/calculisto_uriConfig.cmake.in
        "${PROJECT_BINARY_DIR}/calculisto_uriConfig.cmake"
        INSTALL_DESTINATION "${config_directory}"
    )
    # Version 0.x: a new minor version may break the API.
    write_basic_package_version_file (
        "${PROJECT_BINARY_DIR}/calculisto_uriConfigVersion.cmake"
        COMPATIBILITY SameMinorVersion
        ARCH_INDEPENDENT
    )
    install (FILES
        "${PROJECT_BINARY_DIR}/calculisto_uriConfig.cmake"
        "${PROJECT_BINARY_DIR}/calculisto_uriConfigVersion.cmake"
        DESTINATION "${config_directory}"
    )
endif ()

# The tests, only when this is the main project.
if (PROJECT_IS_TOP_LEVEL)
    include (CTest)
    if (BUILD_TESTING)
        add_subdirectory (tests)
    endif ()
endif ()
