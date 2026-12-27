/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: make_text_tool_export.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __agv_toolbox_make_text_tool_export_h__
#define __agv_toolbox_make_text_tool_export_h__

#include "agile_vision/basic/export_macro.h"

#ifdef PLATFORM_WIN
    #ifdef AGV_MAKE_TEXT_TOOL_EXPORT
        #define AGV_MAKE_TEXT_TOOL_API AGV_WIN_DLL_EXPORT
    #else
        #define AGV_MAKE_TEXT_TOOL_API AGV_WIN_DLL_IMPORT
    #endif
#else
    #define AGV_MAKE_TEXT_TOOL_API
#endif

#endif
