// The real makeMusicSettingManager() lives in musicsingleton.cpp, which pulls in the whole GUI
// application; this is the same singleton accessor without it.
#include "musicsettingmanager.h"
MusicSettingManager *makeMusicSettingManager() { return TTKSingleton<MusicSettingManager>::instance(); }
