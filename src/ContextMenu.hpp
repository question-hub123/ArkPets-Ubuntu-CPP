#pragma once

#include <string>
#include <sys/types.h>
#include <vector>

struct MenuState {
    struct SkinItem {
        int index = 0;
        std::string label;
        bool active = false;
    };
    struct AnimItem {
        std::string name;
        std::string label;
        bool active = false;
    };

    std::vector<SkinItem> skins;
    std::vector<AnimItem> animations;
    bool allowWalk = true;
    bool clickThrough = false;
    float scale = 1.0f;
    int cursorX = 0;
    int cursorY = 0;
};

class ContextMenu {
public:
    ContextMenu() = default;
    ~ContextMenu();

    ContextMenu(const ContextMenu &) = delete;
    ContextMenu &operator=(const ContextMenu &) = delete;

    // Open a native GTK3 popup menu asynchronously (non-blocking).
    bool open(const MenuState &state);

    // Non-blocking check for a selected menu action.
    // Returns true and writes the action string to outAction when a selection is made.
    bool pollAction(std::string &outAction);

    bool isOpen() const { return pid_ > 0; }

    // Terminate any open menu subprocess and release resources.
    void close();

private:
    pid_t pid_ = -1;
    int readFd_ = -1;
    std::string buffer_;
};
