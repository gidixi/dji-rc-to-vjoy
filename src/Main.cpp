#include "App.h"

#include <Windows.h>

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int)
{
    App app;
    return app.run(hInstance);
}
