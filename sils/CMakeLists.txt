cmake_minimum_required(VERSION 3.16)
project(stm32h753zi_sils C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ===========================================
# コンパイルオプション
# ===========================================
add_compile_options(
    -Wall
    -Wextra
    -g
    -O0
)

# ===========================================
# SILS実行ファイル
# ===========================================
add_executable(sils_sim
    src/main_sils.c
    stubs/bsp_stub.c
    # 純粋ロジック層のみリンク（bsp層は除外）
    ../firmware/app/src/app_logic.c
)

target_include_directories(sils_sim PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/stubs
    ${CMAKE_CURRENT_SOURCE_DIR}/../firmware/app/include
)

target_compile_definitions(sils_sim PRIVATE
    SILS_BUILD
    STM32H753xx
    NATIVE_BUILD
)

# カバレッジ設定
option(ENABLE_COVERAGE "Enable code coverage" ON)
if(ENABLE_COVERAGE)
    target_compile_options(sils_sim PRIVATE
        --coverage
        -fprofile-arcs
        -ftest-coverage
    )
    target_link_options(sils_sim PRIVATE --coverage)
endif()

# ===========================================
# CTest 統合
# ===========================================
enable_testing()

add_test(NAME sils_basic 
    COMMAND sils_sim
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

add_test(NAME sils_sensor 
    COMMAND sils_sim --test-sensor
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# ===========================================
# カバレッジレポート生成
# ===========================================
find_program(GCOVR_EXECUTABLE gcovr)
if(GCOVR_EXECUTABLE AND ENABLE_COVERAGE)
    add_custom_target(coverage
        COMMAND ${GCOVR_EXECUTABLE} 
            -r ${CMAKE_SOURCE_DIR}/.. 
            --html coverage.html
            --html-details
        DEPENDS sils_sim
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Generating coverage report with gcovr"
    )
endif()
