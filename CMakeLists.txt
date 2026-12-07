cmake_minimum_required(VERSION 3.25)
project(WindowDiary VERSION 0.28.2 LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)
option(WD_GRAPHICS "Build the native Vulkan desktop game" ON)

add_library(diary_core src/sim.cpp src/life.cpp src/escape.cpp src/encounter.cpp src/plan.cpp src/field.cpp src/exchange.cpp src/social_life.cpp src/districts.cpp src/gallery.cpp src/storage.cpp src/score.cpp src/foley.cpp src/narrative.cpp src/physics.cpp src/care.cpp src/routine.cpp src/progression.cpp src/medical.cpp src/activity_effects.cpp src/enterprise.cpp src/prison.cpp src/community.cpp src/operations.cpp src/action_queue.cpp src/daily_services.cpp src/registration.cpp)
target_sources(diary_core PRIVATE src/prison_map.cpp src/prison_layout.cpp src/operation_board.cpp)
target_include_directories(diary_core PUBLIC src)
target_compile_features(diary_core PUBLIC cxx_std_20)
if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
endif()

add_executable(diary_headless tests/headless.cpp)
target_link_libraries(diary_headless PRIVATE diary_core)
enable_testing()
add_test(NAME diary_simulation COMMAND diary_headless --test "${CMAKE_CURRENT_SOURCE_DIR}/assets/dialogue.txt")
install(TARGETS diary_headless RUNTIME DESTINATION .)

if(WD_GRAPHICS)
    find_package(Vulkan 1.2 REQUIRED COMPONENTS glslc)
    find_package(glfw3 3.4.0 EXACT CONFIG REQUIRED)
    set(runtime "${CMAKE_CURRENT_BINARY_DIR}/assets")
    set(shader_outputs)
    foreach(shader scene.vert scene.frag shadow.vert post.vert post.frag ui.vert ui.frag)
        set(out "${runtime}/${shader}.spv")
        add_custom_command(OUTPUT "${out}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${runtime}"
            COMMAND Vulkan::glslc --target-env=vulkan1.2 -O "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}" -o "${out}"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}"
            VERBATIM)
        list(APPEND shader_outputs "${out}")
    endforeach()
    add_custom_target(diary_assets ALL
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets" "${runtime}"
        DEPENDS ${shader_outputs})
    add_executable(window_diary src/main.cpp src/scene.cpp src/renderer.cpp src/ui.cpp src/gallery_ui.cpp src/storage_ui.cpp src/interactions.cpp src/tutorial.cpp src/audio.cpp src/prison_map_ui.cpp src/operation_board_ui.cpp src/trade_ui.cpp src/information_ui.cpp)
    target_link_libraries(window_diary PRIVATE diary_core Vulkan::Vulkan glfw ${CMAKE_DL_LIBS})
    set_target_properties(window_diary PROPERTIES INSTALL_RPATH "$ORIGIN/lib")
    add_dependencies(window_diary diary_assets)
    install(TARGETS window_diary RUNTIME DESTINATION .)
    install(DIRECTORY "${runtime}/" DESTINATION assets)
else()
    install(FILES assets/dialogue.txt assets/context.txt assets/needs.txt assets/assessment.txt assets/voices-life.txt assets/observations.txt assets/care-notes.txt assets/ambience.txt assets/voices-more.txt assets/ambience-more.txt assets/casebook.txt assets/medical-notes.txt assets/workshop-notes.txt assets/enterprise.txt assets/community.txt assets/services.txt assets/specialist-notes.txt DESTINATION assets)
endif()
install(DIRECTORY licenses/ DESTINATION licenses)

install(FILES README.md DESTINATION .)
install(DIRECTORY docs/art/ DESTINATION docs/art)
