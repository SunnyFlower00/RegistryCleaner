#include "MainWindow.h"

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int showCmd) {
    MainWindow window;
    if (!window.Create(instance, showCmd)) return 1;
    return window.RunLoop();
}