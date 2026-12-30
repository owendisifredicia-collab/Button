LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)

LOCAL_MODULE := TransparentButtons
LOCAL_SRC_FILES := src/main.cpp \
                   src/transparent_buttons.cpp \
                   mod/logger.cpp \
                   mod/texture_loader.cpp \
                   mod/thirdparty/imgui/imgui.cpp \
                   mod/thirdparty/imgui/imgui_draw.cpp \
                   mod/thirdparty/imgui/imgui_tables.cpp \
                   mod/thirdparty/imgui/imgui_widgets.cpp \
                   plugin-sdk/renderware/imgui/imgui_impl_renderware.cpp \
                   plugin-sdk/renderware/imgui/imgui_shared.cpp

LOCAL_CPPFLAGS += -std=c++17 -O2 -DNDEBUG -fvisibility=hidden -fvisibility-inlines-hidden -Wall -Wextra -Wno-unused-parameter
LOCAL_C_INCLUDES += $(LOCAL_PATH) $(LOCAL_PATH)/plugin-sdk $(LOCAL_PATH)/mod/thirdparty
LOCAL_LDLIBS += -llog

include $(BUILD_SHARED_LIBRARY)
