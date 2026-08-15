cmake_minimum_required(VERSION 3.10)

project(halloween)
set(OpenGL_GL_PREFERENCE GLVND)

find_package(OpenGL REQUIRED)
find_package(PkgConfig REQUIRED)

function(configure_deps ARG_TARGET)
    set(ARG_DEPS ${ARGN})
    foreach (DEP IN LISTS ARG_DEPS)
        pkg_check_modules(${DEP} REQUIRED ${DEP})
        if (NOT ${DEP}_FOUND)
            message(FATAL_ERROR "Could not configure target ${ARG_TARGET} as ${DEP} was not found.")
        endif ()

        # set link directory, only required by apple with his weird library directories
        target_link_directories(${ARG_TARGET} PRIVATE ${${DEP}_LIBRARY_DIRS})
        # add the necessary includes
        target_include_directories(${ARG_TARGET} PRIVATE ${${DEP}_INCLUDE_DIRS})
        # link to the libraries
        target_link_libraries(${ARG_TARGET} ${${DEP}_LIBRARIES})
    endforeach (DEP)
endfunction(configure_deps)


add_executable(halloween
        block.cpp
        bspfile.cpp
        bsptree.cpp
        camera.cpp
        collision.cpp
#        collision2.cpp
        console.cpp
        demo.cpp
        display.cpp
        ellipsoide.cpp
        enveffect.cpp
        filesys.cpp
        frustrum.cpp
        game.cpp
        gameover.cpp
        gfx.cpp
        main_sdl.cpp
        image.cpp
        input.cpp
        interface.cpp
        jpeg.cpp
        liste.cpp
        maths.cpp
        menu.cpp
        menu_init.cpp
        menu_mode.cpp
        menu_sel.cpp
        monster.cpp
        mskmodel.cpp
        musicplayer_sdl.cpp
        net_api.cpp
        net_udp.cpp
        objet.cpp
        objet_proc.cpp
        opengl.cpp
        physic.cpp
        player.cpp
        script.cpp
        shader.cpp
        sorting.cpp
        story.cpp
        textdraw.cpp
        tga.cpp
        timer.cpp
        dsound.cpp
        audio_sdl.cpp
#       net_server.cpp  net_dcomp.cpp   net_client.cpp  net_common.cpp
)


configure_deps(halloween sdl2)
target_link_libraries(halloween OpenGL::GL)

# OpenAL for audio (built into macOS)
if(APPLE)
    find_library(OPENAL_LIBRARY OpenAL)
    find_library(AUDIOTOOLBOX_LIBRARY AudioToolbox)
    find_library(COREFOUNDATION_LIBRARY CoreFoundation)
    target_link_libraries(halloween ${OPENAL_LIBRARY} ${AUDIOTOOLBOX_LIBRARY} ${COREFOUNDATION_LIBRARY})
else()
    find_package(OpenAL REQUIRED)
    target_link_libraries(halloween OpenAL::OpenAL)
endif()

set_target_properties(halloween PROPERTIES COMPILE_FLAGS "-Wall -Wextra -Wno-write-strings -Wno-unused-parameter -Wno-deprecated-declarations")
