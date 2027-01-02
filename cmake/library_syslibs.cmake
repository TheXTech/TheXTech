# In this file all the generic platform specific system libraries should be listed

set(THEXTECH_SYSLIBS)

if(WIN32 AND NOT EMSCRIPTEN)
    list(APPEND THEXTECH_SYSLIBS
        "version" opengl32 dbghelp advapi32 kernel32 winmm imm32 setupapi
    )
endif()

if(NINTENDO_SWITCH)
    list(APPEND THEXTECH_SYSLIBS
        EGL glapi drm_nouveau nx pthread GLESv2
    )
endif()

if(NINTENDO_WII)
    set(CMAKE_STANDARD_LIBRARIES "")
    set(CMAKE_C_STANDARD_LIBRARIES "")
    set(CMAKE_CXX_STANDARD_LIBRARIES "")
    list(APPEND THEXTECH_SYSLIBS
        db wiiuse fat bte asnd ogc m
        # vorbisidec ogg
    )
endif()

if(NINTENDO_WIIU)
    set(CMAKE_STANDARD_LIBRARIES "")
    set(CMAKE_C_STANDARD_LIBRARIES "")
    set(CMAKE_CXX_STANDARD_LIBRARIES "")
    list(APPEND THEXTECH_SYSLIBS
        wut m
    )
endif()

if(NINTENDO_3DS)
    list(APPEND THEXTECH_SYSLIBS
        citro2d citro3d ctru #vorbisidec ogg
    )
endif()

if(VITA)
    list(APPEND THEXTECH_SYSLIBS
        # Audio libraries used from a system
        opusfile opus ogg
        # Other system libraries
        debugnet mathneon
        freetype
        png jpeg m
        bz2 zip z pthread
        # Vita specific libs
        SceCtrl_stub SceMotion_stub SceHid_stub SceRtc_stub SceNetCtl_stub SceNet_stub
        SceLibKernel_stub ScePvf_stub SceAppMgr_stub SceAppUtil_stub ScePgf_stub
        ScePower_stub SceCommonDialog_stub
        SceGxm_stub SceDisplay_stub SceSysmodule_stub SceTouch_stub SceAudio_stub
        SceAudioIn_stub vitashark SceShaccCg_stub SceSysmem_stub SceIofilemgr_stub
        SceKernelThreadMgr_stub SceKernelDmacMgr_stub SceVshBridge_stub
    )

    if(THEXTECH_BUILD_GL_ES_MODERN)
        list(APPEND THEXTECH_SYSLIBS
            SceIme_stub
            libIMGEGL_stub
            libgpu_es4_ext_stub
            libGLESv2_stub
        )
    endif()
endif()

if(PSP)
    list(APPEND THEXTECH_SYSLIBS
        GL pspgu pspge pspaudio pspdisplay pspctrl psphprm psppower pspdebug pspvfpu pspvram pthread
    )
endif()

if(NOT WIN32 AND NOT EMSCRIPTEN AND NOT APPLE AND NOT ANDROID AND NOT NINTENDO_SWITCH AND NOT NINTENDO_WIIU)
    if(THEXTECH_BUILD_GL_ES_MODERN AND NOT THEXTECH_BUILD_GL_DESKTOP_MODERN AND NOT THEXTECH_BUILD_GL_DESKTOP_LEGACY)
        find_library(_LIB_GL GLESv2)
    else()
        find_library(_LIB_GL GL)
    endif()

    if(_LIB_GL)
        list(APPEND THEXTECH_SYSLIBS ${_LIB_GL})
    endif()

    if(BCMHOST_H) # Raspberry Pi dependencies
        find_library(BCM_HOST_LIBRARY bcm_host)
        if(BCM_HOST_LIBRARY)
            list(APPEND THEXTECH_SYSLIBS ${BCM_HOST_LIBRARY})
        endif()

        find_library(VCOS_LIBRARY vcos)
        if(VCOS_LIBRARY)
            list(APPEND THEXTECH_SYSLIBS ${VCOS_LIBRARY})
        endif()

        find_library(VCHIQ_ARM_LIBRARY vchiq_arm)
        if(VCHIQ_ARM_LIBRARY)
            list(APPEND THEXTECH_SYSLIBS ${VCHIQ_ARM_LIBRARY})
        endif()
    endif()

    find_library(_lib_pthread pthread)
    if(_lib_pthread)
        list(APPEND THEXTECH_SYSLIBS ${_lib_pthread})
    endif()

    find_library(_lib_dl dl)
    if(_lib_dl)
        list(APPEND THEXTECH_SYSLIBS ${_lib_dl})
    endif()
endif()

if(ANDROID)
    list(APPEND THEXTECH_SYSLIBS
        GLESv1_CM GLESv2 OpenSLES log dl android
    )
endif()

if(HAIKU)
    list(APPEND THEXTECH_SYSLIBS
        be device game media
    )
endif()

if(APPLE)
    macro(xtech_add_macos_library LIBRARY_NAME)
        find_library(MACOS_LIBRARY_${LIBRARY_NAME} ${LIBRARY_NAME})
        if(MACOS_LIBRARY_${LIBRARY_NAME})
            list(APPEND THEXTECH_SYSLIBS ${MACOS_LIBRARY_${LIBRARY_NAME}})
            message("-- Library ${LIBRARY_NAME} found")
        else()
            message("-- Library ${LIBRARY_NAME} NOT found")
        endif()
    endmacro()

    if(MACOS)
        xtech_add_macos_library(CoreAudio)
        xtech_add_macos_library(CoreVideo)
    endif()
    xtech_add_macos_library(CoreHaptics)
    xtech_add_macos_library(GameController)
    xtech_add_macos_library(IOKit)
    if(MACOS)
        xtech_add_macos_library(Carbon)
        xtech_add_macos_library(Cocoa)
        xtech_add_macos_library(ForceFeedback)
    else()
        xtech_add_macos_library(UIKit)
        xtech_add_macos_library(CoreGraphics)
    endif()
    xtech_add_macos_library(Metal)
    xtech_add_macos_library(CoreFoundation)
    xtech_add_macos_library(AudioToolbox)
    if(MACOS)
        xtech_add_macos_library(AudioUnit)
        xtech_add_macos_library(OpenGL)
    else()
        xtech_add_macos_library(Foundation)
        xtech_add_macos_library(CoreMotion)
        xtech_add_macos_library(CoreBluetooth)
        xtech_add_macos_library(StoreKit)
        xtech_add_macos_library(QuartzCore)
        xtech_add_macos_library(AVFoundation)
        xtech_add_macos_library(OpenGLES)
    endif()

    if((IOS OR TVOS) AND (THEXTECH_BUILD_GL_ES_MODERN OR THEXTECH_BUILD_GL_ES_LEGACY))
        xtech_add_macos_library(GLKit)
    endif()
endif()
