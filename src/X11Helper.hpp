#pragma once

#include <GLFW/glfw3.h>

#ifdef __linux__
#define GLFW_EXPOSE_NATIVE_X11
#include <GLFW/glfw3native.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/extensions/shape.h>
#include <cstring>

namespace X11Helper {

inline void applyPetWindowHints(GLFWwindow *win) {
    Display *dpy = glfwGetX11Display();
    Window xwin = glfwGetX11Window(win);
    if (!dpy || !xwin) return;

    // Set utility window type (prevents taskbar clutter on GNOME/KDE/XFCE)
    Atom wmType = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
    Atom wmTypeUtility = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_UTILITY", False);
    XChangeProperty(dpy, xwin, wmType, XA_ATOM, 32, PropModeReplace,
                    reinterpret_cast<unsigned char *>(&wmTypeUtility), 1);

    // Always on top + skip taskbar + skip pager + sticky across workspaces
    Atom wmState = XInternAtom(dpy, "_NET_WM_STATE", False);
    Atom states[4] = {
        XInternAtom(dpy, "_NET_WM_STATE_ABOVE", False),
        XInternAtom(dpy, "_NET_WM_STATE_SKIP_TASKBAR", False),
        XInternAtom(dpy, "_NET_WM_STATE_SKIP_PAGER", False),
        XInternAtom(dpy, "_NET_WM_STATE_STICKY", False)
    };
    XChangeProperty(dpy, xwin, wmState, XA_ATOM, 32, PropModeReplace,
                    reinterpret_cast<unsigned char *>(states), 4);
    XFlush(dpy);
}

inline void setClickThrough(GLFWwindow *win, bool enable) {
    Display *dpy = glfwGetX11Display();
    Window xwin = glfwGetX11Window(win);
    if (!dpy || !xwin) return;

    if (enable) {
        XShapeCombineRectangles(dpy, xwin, ShapeInput, 0, 0, nullptr, 0, ShapeSet, YXBanded);
    } else {
        XShapeCombineMask(dpy, xwin, ShapeInput, 0, 0, None, ShapeSet);
    }
    XFlush(dpy);
}

inline bool getGlobalCursorPos(GLFWwindow *win, int &outX, int &outY) {
    Display *dpy = glfwGetX11Display();
    if (!dpy) return false;

    Window rootRet = 0, childRet = 0;
    int rootX = 0, rootY = 0, winX = 0, winY = 0;
    unsigned int mask = 0;
    if (XQueryPointer(dpy, DefaultRootWindow(dpy), &rootRet, &childRet,
                      &rootX, &rootY, &winX, &winY, &mask)) {
        outX = rootX;
        outY = rootY;
        return true;
    }
    return false;
}

inline bool isAltPressed(GLFWwindow *win) {
    Display *dpy = glfwGetX11Display();
    if (!dpy) return false;

    Window rootRet = 0, childRet = 0;
    int rootX = 0, rootY = 0, winX = 0, winY = 0;
    unsigned int mask = 0;
    if (XQueryPointer(dpy, DefaultRootWindow(dpy), &rootRet, &childRet,
                      &rootX, &rootY, &winX, &winY, &mask)) {
        return (mask & Mod1Mask) != 0;
    }
    return false;
}

} // namespace X11Helper
#else
namespace X11Helper {
inline void applyPetWindowHints(GLFWwindow *) {}
inline void setClickThrough(GLFWwindow *, bool) {}
inline bool getGlobalCursorPos(GLFWwindow *, int &, int &) { return false; }
inline bool isAltPressed(GLFWwindow *) { return false; }
} // namespace X11Helper
#endif
