LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)

LOCAL_MODULE := TransparentButtons
LOCAL_SRC_FILES := src/main.cpp \
                   src/transparent_buttons.cpp

LOCAL_CPPFLAGS += -std=c++17 -O2 -DNDEBUG -fvisibility=hidden -fvisibility-inlines-hidden -Wall -Wextra -Wno-unused-parameter
LOCAL_C_INCLUDES += $(LOCAL_PATH) $(LOCAL_PATH)/plugin-sdk
LOCAL_LDLIBS += -llog

include $(BUILD_SHARED_LIBRARY)
