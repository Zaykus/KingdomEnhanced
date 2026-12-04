#pragma once

// Channel selector passed via compiler flag:
//   -DKE_BUILD_DEV=0  -> Public release build (Music Hub enabled, displays v0.7.3-alpha)
//   -DKE_BUILD_DEV=1  -> Dev build (Music Hub enabled, displays "Dev" with no version number)
#ifndef KE_BUILD_DEV
#define KE_BUILD_DEV 0
#endif

#if KE_BUILD_DEV
#define KE_CHANNEL_NAME     "Dev"
#define KE_DISPLAY_VERSION  "Dev"
#define KE_VERSION_LABEL    "Dev"
#define KE_ENABLE_MUSIC_HUB 1
#else
#define KE_CHANNEL_NAME     "Public"
#define KE_DISPLAY_VERSION  "v" MOD_VERSION_STR
#define KE_VERSION_LABEL    MOD_VERSION_STR
#define KE_ENABLE_MUSIC_HUB 1
#endif
