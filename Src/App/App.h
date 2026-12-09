#if !defined(AG_APP_H)
#define AG_APP_H

#include "Core/Types.h"

bool AppInit();
void AppUpdate(real32 deltaTime);
void AppRender();
bool AppShutdown();

#endif