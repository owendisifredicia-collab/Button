LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)

LOCAL_MODULE := TransparentButtons
LOCAL_SRC_FILES := src/main.cpp \
                   src/transparent_buttons.cpp \
                   mod/logger.cpp \
                   mod/texture_loader.cpp \
                   mod/menu/game_menu.cpp \
                   mod/menu/menu.cpp \
                   mod/menu/menu_items.cpp \
                   mod/menu/menu_screens.cpp \
                   mod/menu/menu_scroll.cpp

LOCAL_CPPFLAGS += -std=c++17 -O2 -DNDEBUG -fvisibility=hidden -fvisibility-inlines-hidden -Wall -Wextra -Wno-unused-parameter
LOCAL_C_INCLUDES += $(LOCAL_PATH) $(LOCAL_PATH)/plugin-sdk $(LOCAL_PATH)/mod/thirdparty
LOCAL_LDLIBS += -llog

include $(BUILD_SHARED_LIBRARY)
