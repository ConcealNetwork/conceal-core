# Use an installed libunbound, or download and build the static library.
# Search Homebrew and MSYS2 prefixes before the default paths.
# The from-source build runs on Unix. It needs OpenSSL headers, make, and
# expat (built here when its headers are not installed, and always on macOS).
# Visual Studio does not compile this library.

set(CONCEAL_UNBOUND_VERSION "1.22.0")
set(CONCEAL_UNBOUND_SHA256 "c5dd1bdef5d5685b2cedb749158dd152c52d44f65529a34ac15cd88d4b1b3d43")
set(CONCEAL_EXPAT_VERSION "2.6.4")
set(CONCEAL_EXPAT_SHA256 "fd03b7172b3bd7427a3e7a812063f74754f24542429b634e0db6511b53fb2278")

function(conceal_unbound_search_hints out_var)
  set(hints "")
  if(DEFINED ENV{UNBOUND_ROOT} AND NOT "$ENV{UNBOUND_ROOT}" STREQUAL "")
    list(APPEND hints "$ENV{UNBOUND_ROOT}")
  endif()
  if(UNBOUND_ROOT)
    list(APPEND hints "${UNBOUND_ROOT}")
  endif()

  if(APPLE)
    find_program(CONCEAL_BREW_EXECUTABLE brew)
    if(CONCEAL_BREW_EXECUTABLE)
      execute_process(
        COMMAND "${CONCEAL_BREW_EXECUTABLE}" --prefix unbound
        OUTPUT_VARIABLE brew_unbound
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE brew_rc)
      if(brew_rc EQUAL 0 AND EXISTS "${brew_unbound}/include/unbound.h")
        list(APPEND hints "${brew_unbound}")
      endif()
    endif()
    foreach(candidate /opt/homebrew/opt/unbound /usr/local/opt/unbound)
      if(EXISTS "${candidate}/include/unbound.h")
        list(APPEND hints "${candidate}")
      endif()
    endforeach()
  endif()

  if(WIN32)
    if(DEFINED ENV{MINGW_PREFIX} AND NOT "$ENV{MINGW_PREFIX}" STREQUAL "")
      list(APPEND hints "$ENV{MINGW_PREFIX}")
    endif()
    foreach(candidate
        /ucrt64 /mingw64 /clang64 /mingw32
        C:/msys64/ucrt64 C:/msys64/mingw64 C:/msys64/clang64
        C:/tools/msys64/ucrt64 C:/tools/msys64/mingw64 C:/tools/msys64/clang64)
      if(EXISTS "${candidate}/include/unbound.h")
        list(APPEND hints "${candidate}")
      endif()
    endforeach()
  endif()

  if(hints)
    list(REMOVE_DUPLICATES hints)
  endif()
  set(${out_var} "${hints}" PARENT_SCOPE)
endfunction()

function(conceal_hint_openssl_root)
  if(OPENSSL_ROOT_DIR)
    return()
  endif()

  if(APPLE)
    find_program(CONCEAL_BREW_EXECUTABLE brew)
    if(CONCEAL_BREW_EXECUTABLE)
      execute_process(
        COMMAND "${CONCEAL_BREW_EXECUTABLE}" --prefix openssl@3
        OUTPUT_VARIABLE brew_openssl
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE brew_rc)
      if(brew_rc EQUAL 0 AND EXISTS "${brew_openssl}/include/openssl/ssl.h")
        set(OPENSSL_ROOT_DIR "${brew_openssl}" PARENT_SCOPE)
        return()
      endif()
    endif()
    foreach(candidate /opt/homebrew/opt/openssl@3 /usr/local/opt/openssl@3)
      if(EXISTS "${candidate}/include/openssl/ssl.h")
        set(OPENSSL_ROOT_DIR "${candidate}" PARENT_SCOPE)
        return()
      endif()
    endforeach()
  endif()
endfunction()

function(conceal_use_unbound target)
  if(UNBOUND_INCLUDE_DIR STREQUAL "UNBOUND_INCLUDE_DIR-NOTFOUND")
    unset(UNBOUND_INCLUDE_DIR CACHE)
  endif()
  if(UNBOUND_LIBRARY STREQUAL "UNBOUND_LIBRARY-NOTFOUND")
    unset(UNBOUND_LIBRARY CACHE)
  endif()

  conceal_unbound_search_hints(CONCEAL_UNBOUND_HINTS)
  find_path(UNBOUND_INCLUDE_DIR unbound.h
    HINTS ${CONCEAL_UNBOUND_HINTS}
    PATH_SUFFIXES include)
  find_library(UNBOUND_LIBRARY NAMES unbound
    HINTS ${CONCEAL_UNBOUND_HINTS}
    PATH_SUFFIXES lib lib64)
  if(UNBOUND_INCLUDE_DIR AND UNBOUND_LIBRARY)
    message(STATUS "Using installed libunbound: ${UNBOUND_LIBRARY}")
    target_include_directories(${target} PUBLIC ${UNBOUND_INCLUDE_DIR})
    target_compile_definitions(${target} PUBLIC HAVE_UNBOUND=1)
    # Plain signature. MinGW already links Common that way (dnsapi), and CMake
    # rejects mixing it with PUBLIC. The plain form still propagates to dependents.
    target_link_libraries(${target} ${UNBOUND_LIBRARY})
    return()
  endif()

  if(NOT UNIX)
    if(MINGW)
      message(STATUS "libunbound was not found. Install the MSYS2 unbound package for this environment (UCRT64: mingw-w64-ucrt-x86_64-unbound). DNS checkpoint lookups fail closed.")
    elseif(WIN32)
      message(STATUS "libunbound was not found and cannot be compiled with the Visual Studio generator. DNS checkpoint lookups fail closed.")
    else()
      message(STATUS "libunbound was not found and will not be built on this generator. DNS checkpoint lookups fail closed.")
    endif()
    return()
  endif()

  conceal_hint_openssl_root()
  find_package(OpenSSL QUIET)
  find_package(Threads REQUIRED)
  if(NOT OPENSSL_FOUND)
    message(STATUS "OpenSSL headers were not found. DNS checkpoint lookups fail closed.")
    return()
  endif()
  get_filename_component(CONCEAL_OPENSSL_PREFIX "${OPENSSL_INCLUDE_DIR}" DIRECTORY)

  set(CONCEAL_SSL_LIBS OpenSSL::SSL OpenSSL::Crypto)
  if(APPLE)
    foreach(libdir lib lib64)
      if(EXISTS "${CONCEAL_OPENSSL_PREFIX}/${libdir}/libssl.a" AND EXISTS "${CONCEAL_OPENSSL_PREFIX}/${libdir}/libcrypto.a")
        set(CONCEAL_SSL_LIBS
          "${CONCEAL_OPENSSL_PREFIX}/${libdir}/libssl.a"
          "${CONCEAL_OPENSSL_PREFIX}/${libdir}/libcrypto.a"
          z)
        message(STATUS "Linking static OpenSSL from ${CONCEAL_OPENSSL_PREFIX}/${libdir}")
        break()
      endif()
    endforeach()
  endif()

  set(CONCEAL_OSX_TARGET_CMAKE_ARG "")
  set(CONCEAL_OSX_TARGET_ENV "")
  if(APPLE AND CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CONCEAL_OSX_TARGET_CMAKE_ARG "-DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    set(CONCEAL_OSX_TARGET_ENV "MACOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
  endif()

  set(CONCEAL_EXPAT_PREFIX "${CMAKE_BINARY_DIR}/expat-install")
  # The macOS SDK expat is a tbd under a prefix ./configure will not use.
  # Build the static library there. Other Unix systems may use the system copy.
  if(NOT APPLE)
    find_path(CONCEAL_EXPAT_INCLUDE_DIR NAMES expat.h)
    find_library(CONCEAL_EXPAT_LIBRARY NAMES expat)
  endif()
  if(NOT APPLE AND CONCEAL_EXPAT_INCLUDE_DIR AND CONCEAL_EXPAT_LIBRARY)
    get_filename_component(CONCEAL_EXPAT_PREFIX "${CONCEAL_EXPAT_INCLUDE_DIR}" DIRECTORY)
    set(CONCEAL_EXPAT_LINK "${CONCEAL_EXPAT_LIBRARY}")
    set(CONCEAL_EXPAT_DEP "")
  else()
    include(ExternalProject)
    ExternalProject_Add(expat_ext
      URL "https://github.com/libexpat/libexpat/releases/download/R_2_6_4/expat-${CONCEAL_EXPAT_VERSION}.tar.gz"
      URL_HASH "SHA256=${CONCEAL_EXPAT_SHA256}"
      CMAKE_ARGS
        -DCMAKE_INSTALL_PREFIX=${CONCEAL_EXPAT_PREFIX}
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
        -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON
        ${CONCEAL_OSX_TARGET_CMAKE_ARG}
        -DEXPAT_BUILD_TOOLS=OFF
        -DEXPAT_BUILD_EXAMPLES=OFF
        -DEXPAT_BUILD_TESTS=OFF
        -DEXPAT_SHARED_LIBS=OFF
      BUILD_BYPRODUCTS "${CONCEAL_EXPAT_PREFIX}/lib/libexpat.a"
      UPDATE_COMMAND ""
    )
    set(CONCEAL_EXPAT_LINK "${CONCEAL_EXPAT_PREFIX}/lib/libexpat.a")
    set(CONCEAL_EXPAT_DEP expat_ext)
  endif()

  include(ExternalProject)
  find_program(CONCEAL_MAKE_EXECUTABLE NAMES gmake make REQUIRED)
  if(CONCEAL_OSX_TARGET_ENV)
    set(CONCEAL_UNBOUND_BUILD_COMMAND
      ${CMAKE_COMMAND} -E env ${CONCEAL_OSX_TARGET_ENV} ${CONCEAL_MAKE_EXECUTABLE} -j2)
  else()
    set(CONCEAL_UNBOUND_BUILD_COMMAND ${CONCEAL_MAKE_EXECUTABLE} -j2)
  endif()
  set(CONCEAL_UNBOUND_PREFIX "${CMAKE_BINARY_DIR}/unbound-install")
  ExternalProject_Add(unbound_ext
    URL "https://nlnetlabs.nl/downloads/unbound/unbound-${CONCEAL_UNBOUND_VERSION}.tar.gz"
    URL_HASH "SHA256=${CONCEAL_UNBOUND_SHA256}"
    BUILD_IN_SOURCE 1
    CONFIGURE_COMMAND ${CMAKE_COMMAND} -E env
      ${CONCEAL_OSX_TARGET_ENV}
      CC=${CMAKE_C_COMPILER}
      CFLAGS=-fPIC
      ./configure
        --prefix=${CONCEAL_UNBOUND_PREFIX}
        --libdir=${CONCEAL_UNBOUND_PREFIX}/lib
        --with-libunbound-only
        --disable-shared
        --enable-static
        --with-libevent=no
        --disable-rpath
        --with-ssl=${CONCEAL_OPENSSL_PREFIX}
        --with-libexpat=${CONCEAL_EXPAT_PREFIX}
    BUILD_COMMAND ${CONCEAL_UNBOUND_BUILD_COMMAND}
    INSTALL_COMMAND ${CONCEAL_MAKE_EXECUTABLE} install
    BUILD_BYPRODUCTS "${CONCEAL_UNBOUND_PREFIX}/lib/libunbound.a"
    UPDATE_COMMAND ""
  )
  if(CONCEAL_EXPAT_DEP)
    add_dependencies(unbound_ext ${CONCEAL_EXPAT_DEP})
  endif()

  message(STATUS "libunbound ${CONCEAL_UNBOUND_VERSION} will be built into ${CONCEAL_UNBOUND_PREFIX}")
  add_dependencies(${target} unbound_ext)
  target_include_directories(${target} PUBLIC "${CONCEAL_UNBOUND_PREFIX}/include")
  target_compile_definitions(${target} PUBLIC HAVE_UNBOUND=1)
  # Same plain signature as the installed-library path above.
  target_link_libraries(${target}
    "${CONCEAL_UNBOUND_PREFIX}/lib/libunbound.a"
    "${CONCEAL_EXPAT_LINK}"
    ${CONCEAL_SSL_LIBS}
    Threads::Threads
  )
endfunction()
