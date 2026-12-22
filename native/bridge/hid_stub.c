/* SPDX-License-Identifier: MIT */
/* SDL is built without HIDAPI (pads come through Android), but its
 * HIDDeviceManager.java still calls these two. Nothing ever starts the rest. */
#include <jni.h>
JNIEXPORT void JNICALL Java_org_libsdl_app_HIDDeviceManager_HIDDeviceRegisterCallback(JNIEnv *e, jobject t) { (void)e; (void)t; }
JNIEXPORT void JNICALL Java_org_libsdl_app_HIDDeviceManager_HIDDeviceReleaseCallback(JNIEnv *e, jobject t) { (void)e; (void)t; }
