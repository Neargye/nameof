include(CheckCXXCompilerFlag)

include(CheckCXXSourceCompiles)

# test_standalone.cpp checks that the header version matches the CMake project version.
add_compile_definitions(
    NAMEOF_TEST_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    NAMEOF_TEST_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    NAMEOF_TEST_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)

if(CMAKE_CXX_COMPILER_ID MATCHES "MSVC" OR (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC"))
    set(OPTIONS /W4 /WX)
    set(NAMEOF_TEST_FLAG_PREFIX /std:)
    set(NAMEOF_CPP26_STANDARD_FLAG c++latest)
    set(NAMEOF_NO_RTTI_OPTION /GR-)
    check_cxx_compiler_flag(/permissive- HAS_PERMISSIVE_FLAG)
    if(HAS_PERMISSIVE_FLAG)
        list(APPEND OPTIONS /permissive-)
    endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(OPTIONS -Wall -Wextra -pedantic-errors -Werror ${NAMEOF_STRICT_WARNINGS})
    set(NAMEOF_TEST_FLAG_PREFIX -std=)
    set(NAMEOF_CPP26_STANDARD_FLAG c++26)
    set(NAMEOF_NO_RTTI_OPTION -fno-rtti)
endif()

set(NAMEOF_STD_REFLECTION_COMPILE_OPTIONS)
set(NAMEOF_CAN_COMPILE_STD_REFLECTION FALSE)
if(NAMEOF_TEST_FLAG_PREFIX)
    check_cxx_compiler_flag(
        "${NAMEOF_TEST_FLAG_PREFIX}${NAMEOF_CPP26_STANDARD_FLAG}"
        NAMEOF_HAS_CPP26_FLAG
    )
endif()

if(NAMEOF_HAS_CPP26_FLAG)
    # Probe the header itself, so the tests follow its backend selection.
    set(NAMEOF_STD_REFLECTION_PROBE [[
        #include <nameof.hpp>
        enum class reflected_enum { first = 900, alias = 900 };
        static_assert(nameof::detail::reflection::enumerators_v<reflected_enum>.size() == 2);
        static_assert(nameof::nameof_enum(reflected_enum::alias) == "first");
        static_assert(nameof::nameof_enum<reflected_enum::alias>() == "first");
        template <const char*> struct name_pointer {};
        name_pointer<nameof::nameof_enum(reflected_enum::alias).data()> pointer_check;
        int main() {}
    ]])
    set(NAMEOF_SAVED_REQUIRED_FLAGS "${CMAKE_REQUIRED_FLAGS}")
    set(NAMEOF_SAVED_REQUIRED_INCLUDES "${CMAKE_REQUIRED_INCLUDES}")
    set(CMAKE_REQUIRED_FLAGS "${CMAKE_REQUIRED_FLAGS} ${NAMEOF_TEST_FLAG_PREFIX}${NAMEOF_CPP26_STANDARD_FLAG}")
    list(APPEND CMAKE_REQUIRED_INCLUDES "${PROJECT_SOURCE_DIR}/include")
    check_cxx_source_compiles(
        "${NAMEOF_STD_REFLECTION_PROBE}"
        NAMEOF_CAN_COMPILE_STD_REFLECTION_BY_DEFAULT
    )
    if(NAMEOF_CAN_COMPILE_STD_REFLECTION_BY_DEFAULT)
        set(NAMEOF_CAN_COMPILE_STD_REFLECTION TRUE)
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set(CMAKE_REQUIRED_FLAGS "${CMAKE_REQUIRED_FLAGS} -freflection")
        check_cxx_source_compiles(
            "${NAMEOF_STD_REFLECTION_PROBE}"
            NAMEOF_CAN_COMPILE_STD_REFLECTION_WITH_GNU_OPTION
        )
        if(NAMEOF_CAN_COMPILE_STD_REFLECTION_WITH_GNU_OPTION)
            set(NAMEOF_CAN_COMPILE_STD_REFLECTION TRUE)
            list(APPEND NAMEOF_STD_REFLECTION_COMPILE_OPTIONS -freflection)
        endif()
    endif()
    set(CMAKE_REQUIRED_FLAGS "${NAMEOF_SAVED_REQUIRED_FLAGS}")
    set(CMAKE_REQUIRED_INCLUDES "${NAMEOF_SAVED_REQUIRED_INCLUDES}")
    unset(NAMEOF_SAVED_REQUIRED_FLAGS)
    unset(NAMEOF_SAVED_REQUIRED_INCLUDES)
    unset(NAMEOF_STD_REFLECTION_PROBE)
endif()

add_library(nameof-test-main OBJECT test_main.cpp)
target_compile_options(nameof-test-main PRIVATE ${OPTIONS})
target_include_directories(nameof-test-main PUBLIC 3rdparty)
target_compile_definitions(nameof-test-main
    PUBLIC DOCTEST_CONFIG_USE_STD_HEADERS
    INTERFACE FMT_HEADER_ONLY
)
target_compile_features(nameof-test-main PRIVATE cxx_std_17)
set_target_properties(nameof-test-main PROPERTIES CXX_EXTENSIONS OFF)
if(NAMEOF_TEST_FLAG_PREFIX STREQUAL "/std:")
    target_compile_options(nameof-test-main INTERFACE /utf-8)
endif()
if(NAMEOF_TEST_REQUIRE_FMT)
    target_compile_definitions(nameof-test-main INTERFACE NAMEOF_TEST_REQUIRE_FMT)
endif()

function(make_test src target std)
    cmake_parse_arguments(PARSE_ARGV 3 TEST "DOCTEST" "" "")
    add_executable(${target} ${src})
    target_compile_options(${target} PRIVATE ${OPTIONS})
    target_link_libraries(${target} PRIVATE ${PROJECT_NAME})
    if(TEST_DOCTEST)
        target_link_libraries(${target} PRIVATE nameof-test-main)
    endif()
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(std)
        target_compile_features(${target} PRIVATE cxx_std_${std})
        set_target_properties(${target} PROPERTIES CXX_STANDARD ${std} CXX_STANDARD_REQUIRED ON)
        # These tests expect compiler-specific range semantics, even in newer language modes.
        target_compile_definitions(${target} PRIVATE NAMEOF_FORCE_COMPILER_SPECIFIC_REFLECTION=1)
    endif()
    add_test(NAME ${target} COMMAND ${target})
endfunction()

function(make_compile_fail_test case_name case_id expected_text)
    cmake_parse_arguments(PARSE_ARGV 3 TEST "REFLECTION" "UNEXPECTED_TEXT" "")
    if(TEST_REFLECTION)
        set(target "compile-fail-reflection-${case_name}")
        set(src reflection_compile_fail.cpp)
        set(case_definition NAMEOF_REFLECTION_COMPILE_FAIL_CASE=${case_id})
    else()
        set(target "compile-fail-${case_name}")
        set(src compile_fail.cpp)
        set(case_definition NAMEOF_COMPILE_FAIL_CASE=${case_id})
    endif()

    add_executable(${target} EXCLUDE_FROM_ALL ${src})
    target_compile_options(${target} PRIVATE ${OPTIONS})
    target_compile_definitions(${target} PRIVATE ${case_definition})
    target_link_libraries(${target} PRIVATE ${PROJECT_NAME})
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(TEST_REFLECTION)
        target_compile_options(${target} PRIVATE
            "${NAMEOF_TEST_FLAG_PREFIX}${NAMEOF_CPP26_STANDARD_FLAG}"
            ${NAMEOF_STD_REFLECTION_COMPILE_OPTIONS}
        )
    else()
        target_compile_definitions(${target} PRIVATE NAMEOF_FORCE_COMPILER_SPECIFIC_REFLECTION=1)
    endif()

    add_test(
        NAME ${target}
        COMMAND ${CMAKE_COMMAND}
            "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
            "-DTARGET_NAME=${target}"
            "-DCONFIG=$<CONFIG>"
            "-DEXPECTED_TEXT=${expected_text}"
            "-DUNEXPECTED_TEXT=${TEST_UNEXPECTED_TEXT}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/check_compile_fail.cmake"
    )
    set_tests_properties(${target} PROPERTIES RUN_SERIAL TRUE)
endfunction()

# nvc++ cannot name enums declared inside functions, which the other suites use.
if(CMAKE_CXX_COMPILER_ID STREQUAL "NVHPC")
    make_test(test_nvcc.cpp test-nvcc-cpp17 17)
    make_test(test_nvcc.cpp test-nvcc-cpp20 20)
    return()
endif()

make_test(test.cpp test-cpp17 17 DOCTEST)
make_test(test_aliases.cpp test_aliases-cpp17 17 DOCTEST)
make_test(test_fmt_order.cpp test-fmt-order-cpp17 17 DOCTEST)
make_test(test_fmt_custom.cpp test-fmt-custom-cpp17 17 DOCTEST)
make_test(test_range.cpp test-range-cpp17 17)
make_test(test_range_negative.cpp test-range-negative-cpp17 17)
make_test(test_range_wide.cpp test-range-wide-cpp17 17)
make_test(test_resharper.cpp test-resharper-cpp17 17)
make_test(test_reflection.cpp test-reflection-force-compiler-specific-cpp17 17 DOCTEST)
make_test(test_standalone.cpp test-standalone-cpp17 17)
if(NAMEOF_TEST_FLAG_PREFIX STREQUAL "-std=")
    # test_standalone.cpp declares globals with common names before the header.
    target_compile_options(test-standalone-cpp17 PRIVATE -Wshadow)
endif()
# test_config.hpp forces the scanner and installs a counting NAMEOF_ASSERT.
set(NAMEOF_TEST_CONFIG_FILE "NAMEOF_CONFIG_FILE=\"${CMAKE_CURRENT_SOURCE_DIR}/test_config.hpp\"")
make_test(test_standalone.cpp test-standalone-config-cpp17 17)
target_compile_definitions(test-standalone-config-cpp17 PRIVATE ${NAMEOF_TEST_CONFIG_FILE})
# test_shared_config.cpp is a second translation unit using the same enums and customizations.
set(backend_sources test_backend.cpp test_shared_config.cpp)
make_test("${backend_sources}" test-backend-cpp17 17)
make_test("${backend_sources}" test-backend-fallback-cpp17 17)
target_compile_definitions(test-backend-fallback-cpp17 PRIVATE NAMEOF_DETAIL_TEST_FALLBACK=1)
make_test(test_aliases.cpp test-aliases-fallback-cpp17 17 DOCTEST)
target_compile_definitions(test-aliases-fallback-cpp17 PRIVATE NAMEOF_DETAIL_TEST_FALLBACK=1)
make_test(test_reflection.cpp test-semantics-fallback-cpp17 17 DOCTEST)
target_compile_definitions(test-semantics-fallback-cpp17 PRIVATE NAMEOF_DETAIL_TEST_FALLBACK=1)

if(NAMEOF_NO_RTTI_OPTION)
    make_test(test_standalone.cpp test-standalone-no-rtti-cpp17 17)
    target_compile_options(test-standalone-no-rtti-cpp17 PRIVATE ${NAMEOF_NO_RTTI_OPTION})
    target_compile_definitions(test-standalone-no-rtti-cpp17 PRIVATE NAMEOF_TEST_NO_RTTI=1)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 11)
    make_test(test_standalone.cpp test-standalone-wconversion-cpp17 17)
    target_compile_options(test-standalone-wconversion-cpp17 PRIVATE -Wconversion)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Also implied by -fsanitize=undefined: GCC then rejects `&T::method == nullptr` in constant expressions.
    make_test(test_standalone.cpp test-standalone-no-delete-null-pointer-checks-cpp17 17)
    target_compile_options(test-standalone-no-delete-null-pointer-checks-cpp17 PRIVATE -fno-delete-null-pointer-checks)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    foreach(convention IN ITEMS Gv Gr Gz)
        check_cxx_compiler_flag("/${convention}" NAMEOF_HAS_${convention})
        if(NAMEOF_HAS_${convention})
            # NAMEOF_MEMBER and NAMEOF_POINTER parse function names that carry the convention: C++17 since MSVC 19.44, C++20 before.
            foreach(std IN ITEMS 17 20)
                make_test(test_standalone.cpp test-standalone-${convention}-cpp${std} ${std})
                target_compile_options(test-standalone-${convention}-cpp${std} PRIVATE /${convention})
            endforeach()
        endif()
    endforeach()
endif()

make_compile_fail_test(expression-no-name 1 "NAMEOF requires a named expression")
make_compile_fail_test(inverted-range 2 "nameof::customize::enum_range min must not be greater than max" UNEXPECTED_TEXT "detail::names_v<")
make_compile_fail_test(range-too-large 3 "nameof::customize::enum_range must contain fewer than UINT16_MAX values" UNEXPECTED_TEXT "detail::names_v<")
make_compile_fail_test(range-not-int 4 "nameof::customize::enum_range bounds must fit in int" UNEXPECTED_TEXT "narrow")
make_compile_fail_test(range-min-not-int 5 "nameof::customize::enum_range bounds must fit in int" UNEXPECTED_TEXT "narrow")
make_compile_fail_test(range-unsigned-not-int 6 "nameof::customize::enum_range bounds must fit in int" UNEXPECTED_TEXT "narrow")
make_compile_fail_test(range-full-int 7 "nameof::customize::enum_range must contain fewer than UINT16_MAX values" UNEXPECTED_TEXT "detail::names_v<")
make_compile_fail_test(name-too-long 8 "nameof::cstring supports names of at most UINT16_MAX characters")
make_compile_fail_test(unnamed-struct-short-name 9 "nameof::nameof_short_type requires a type with a short name")
make_compile_fail_test(unnamed-enum-short-name 10 "nameof::nameof_short_type requires a type with a short name")
make_compile_fail_test(forward-declared-enum 11 "nameof::nameof_enum requires a defined enum")
make_compile_fail_test(empty-enum 12 "nameof::nameof_enum requires a defined enum")
make_compile_fail_test(enum-out-of-range 13 "nameof::nameof_enum requires a defined enum")
make_compile_fail_test(enum-flag-without-bits 14 "nameof::nameof_enum_flag requires a defined enum")
make_compile_fail_test(require-and-force-reflection 15 "NAMEOF_REQUIRE_STD_REFLECTION and NAMEOF_FORCE_COMPILER_SPECIFIC_REFLECTION cannot be used together")
make_compile_fail_test(require-std-reflection 16 "NAMEOF_REQUIRE_STD_REFLECTION requires C++26 standard reflection support")
make_compile_fail_test(no-assert-and-assert 17 "NAMEOF_NO_ASSERT and NAMEOF_ASSERT cannot be used together")
make_compile_fail_test(range-not-integral 18 "nameof::customize::enum_range min must be integral" UNEXPECTED_TEXT "cmp_less")
make_compile_fail_test(range-not-integral-unsigned 19 "nameof::customize::enum_range min must be integral" UNEXPECTED_TEXT "cmp_less")
make_compile_fail_test(range-max-not-integral 20 "nameof::customize::enum_range max must be integral" UNEXPECTED_TEXT "cmp_less")
make_compile_fail_test(full-expression-no-name 21 "NAMEOF_FULL requires a named expression")
make_compile_fail_test(cast-no-name 23 "NAMEOF requires a named expression")
make_compile_fail_test(full-cast-no-name 24 "NAMEOF_FULL requires a named expression")
make_compile_fail_test(functional-cast-no-name 25 "NAMEOF requires a named expression")
make_compile_fail_test(global-range-max-not-integral 26 "nameof::customize::enum_range max must be integral")
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    make_compile_fail_test(pretty-function-macro 22 "nameof requires the builtin __PRETTY_FUNCTION__, not a macro")
endif()

foreach(std IN ITEMS 20 23 26)
    if("cxx_std_${std}" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
        make_test(test.cpp test-cpp${std} ${std} DOCTEST)
        make_test(test_aliases.cpp test_aliases-cpp${std} ${std} DOCTEST)
        make_test(test_fmt_order.cpp test-fmt-order-cpp${std} ${std} DOCTEST)
        make_test(test_fmt_custom.cpp test-fmt-custom-cpp${std} ${std} DOCTEST)
        make_test("${backend_sources}" test-backend-cpp${std} ${std})
        if(std EQUAL 20 AND NAMEOF_NO_RTTI_OPTION)
            make_test(test_standalone.cpp test-standalone-no-rtti-cpp20 20)
            target_compile_options(test-standalone-no-rtti-cpp20 PRIVATE ${NAMEOF_NO_RTTI_OPTION})
            target_compile_definitions(test-standalone-no-rtti-cpp20 PRIVATE NAMEOF_TEST_NO_RTTI=1)
        endif()
        if(std EQUAL 20 OR std EQUAL 23)
            make_test(test_range.cpp test-range-cpp${std} ${std})
            make_test(test_range_negative.cpp test-range-negative-cpp${std} ${std})
            make_test(test_resharper.cpp test-resharper-cpp${std} ${std})
            # Also runs the traced flag customization test, which needs std::is_constant_evaluated.
            make_test(test_reflection.cpp test-reflection-force-compiler-specific-cpp${std} ${std} DOCTEST)
            # <format> exists only in C++20 and later, C++23 formats cstring as a character range.
            make_test(test_standalone.cpp test-standalone-no-assert-no-format-cpp${std} ${std})
            target_compile_definitions(test-standalone-no-assert-no-format-cpp${std} PRIVATE NAMEOF_NO_ASSERT NAMEOF_NO_STD_FORMAT)
        endif()
    endif()
endforeach()

if(NAMEOF_CAN_COMPILE_STD_REFLECTION)
    make_test(test.cpp test-reflection-cpp26 "" DOCTEST)
    make_test(test_aliases.cpp test_aliases-reflection-cpp26 "" DOCTEST)
    make_test(test_reflection.cpp test-reflection-semantics-cpp26 "" DOCTEST)

    make_test("${backend_sources}" test-backend-reflection-cpp26 "")
    # The tiny-enum lookup must also work without expansion statements.
    make_test("${backend_sources}" test-backend-no-expansion-cpp26 "")
    if(NAMEOF_TEST_FLAG_PREFIX STREQUAL "/std:")
        target_compile_options(test-backend-no-expansion-cpp26 PRIVATE /U__cpp_expansion_statements)
    else()
        target_compile_options(test-backend-no-expansion-cpp26 PRIVATE -U__cpp_expansion_statements)
    endif()

    # Checks that NAMEOF_DETAIL_USE_STD_REFLECTION does not leak.
    make_test(test_standalone.cpp test-standalone-reflection-cpp26 "")
    target_compile_definitions(test-standalone-reflection-cpp26 PRIVATE NAMEOF_NO_NAMED_ZERO_IN_FLAGS)

    make_test(test_reflection.cpp test-reflection-force-compiler-specific-cpp26 "" DOCTEST)
    target_compile_definitions(test-reflection-force-compiler-specific-cpp26 PRIVATE NAMEOF_FORCE_COMPILER_SPECIFIC_REFLECTION=1)

    # The config file must be read before the backend is selected.
    make_test(test_standalone.cpp test-standalone-config-cpp26 "")
    target_compile_definitions(test-standalone-config-cpp26 PRIVATE ${NAMEOF_TEST_CONFIG_FILE})

    set(reflection_targets test-reflection-cpp26 test_aliases-reflection-cpp26 test-reflection-semantics-cpp26 test-backend-reflection-cpp26 test-backend-no-expansion-cpp26 test-standalone-reflection-cpp26)
    foreach(target IN LISTS reflection_targets)
        target_compile_definitions(${target} PRIVATE NAMEOF_TEST_STD_REFLECTION=1 NAMEOF_REQUIRE_STD_REFLECTION)
    endforeach()
    foreach(target IN LISTS reflection_targets ITEMS test-reflection-force-compiler-specific-cpp26 test-standalone-config-cpp26)
        target_compile_options(${target} PRIVATE
            "${NAMEOF_TEST_FLAG_PREFIX}${NAMEOF_CPP26_STANDARD_FLAG}"
            ${NAMEOF_STD_REFLECTION_COMPILE_OPTIONS}
        )
    endforeach()

    make_compile_fail_test(
        incomplete-enum
        1
        "nameof::nameof_enum requires a complete enum definition"
        REFLECTION
    )
    make_compile_fail_test(
        incomplete-enum-constant
        2
        "nameof::nameof_enum requires a complete enum definition"
        REFLECTION
    )
endif()
