// Two properties on the window, the ones KWin reads to find an application menu on D-Bus. See GlobalMenu.h.
#include <X11/Xlib.h>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
bool smwMenuProperties(void* nativeWindow, const char* busName, const char* path);
bool smwMenuProperties(void* nativeWindow, const char* busName, const char* path) {
    static void* lib = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL); if (!lib || !nativeWindow || !busName) return false;
    const auto open = reinterpret_cast<decltype(&XOpenDisplay)>(dlsym(lib, "XOpenDisplay")); const auto atom = reinterpret_cast<decltype(&XInternAtom)>(dlsym(lib, "XInternAtom"));
    const auto set = reinterpret_cast<decltype(&XChangeProperty)>(dlsym(lib, "XChangeProperty")); const auto close = reinterpret_cast<decltype(&XCloseDisplay)>(dlsym(lib, "XCloseDisplay"));
    if (!open || !atom || !set || !close) return false;
    Display* d = open(nullptr); if (!d) return false;
    const auto w = Window(reinterpret_cast<uintptr_t>(nativeWindow)); const Atom string = 31;   // XA_STRING
    auto put = [&](const char* name, const char* v) { set(d, w, atom(d, name, False), string, 8, PropModeReplace, reinterpret_cast<const unsigned char*>(v), int(std::strlen(v))); };
    put("_KDE_NET_WM_APPMENU_SERVICE_NAME", busName); put("_KDE_NET_WM_APPMENU_OBJECT_PATH", path); close(d); return true;
}
