#pragma once

#include "ContextMenu.hpp"
#include "SpineRenderer.hpp"
#include <GLFW/glfw3.h>
#include <random>
#include <string>
#include <vector>

struct SkinEntry {
    std::string id;
    std::string label;
    std::string atlasPath;
    std::string skelPath;
};

struct PetConfig {
    std::string modelsDir = "models";
    int skinIndex = 0;
    float scale = 1.0f;
    int fps = 60;
    int marginBottom = 0;
    bool allowWalk = true;
};

class PetApp {
public:
    explicit PetApp(const PetConfig &cfg);
    ~PetApp();

    bool init();
    void run();

private:
    enum class State {
        Idle,
        Walk,
        Interact,
        SpecialPose,
        Dragging,
        Falling
    };

    void discoverSkins();
    bool loadSkin(int index);
    void fitWindowToBounds(const AnimBounds &bounds);
    void updateWindowSize();
    void updateAI(float dt);
    void updatePhysics(float dt);
    void enterIdle();
    void enterWalk(bool right);
    void triggerInteract();
    void cycleSpecialPose();
    void playAnimationFromMenu(const std::string &animName);
    void openContextMenu();
    void handleMenuAction(const std::string &action);
    void setScale(float newScale);
    void setClickThroughEnabled(bool enable);
    void syncClickThrough();
    void printControls() const;

    // GLFW callbacks
    static void onMouseButton(GLFWwindow *win, int button, int action, int mods);
    static void onKey(GLFWwindow *win, int key, int scancode, int action, int mods);
    static void onScroll(GLFWwindow *win, double xoffset, double yoffset);

    void handleMouseButton(int button, int action);
    void handleKey(int key, int action);
    void handleScroll(double yoffset);

    PetConfig cfg_;
    GLFWwindow *window_ = nullptr;
    SpineRenderer renderer_;
    ContextMenu contextMenu_;
    std::vector<SkinEntry> skins_;
    int currentSkin_ = 0;

    // Monitor & window geometry
    int monX_ = 0, monY_ = 0, monW_ = 1920, monH_ = 1080;
    float baseWinW_ = 300.0f, baseWinH_ = 300.0f, baseFootMargin_ = 18.0f;
    int winW_ = 320, winH_ = 320;
    float winX_ = 200.0f, winY_ = 200.0f;
    float velX_ = 0.0f, velY_ = 0.0f;

    // State & AI
    State state_ = State::Idle;
    bool facingRight_ = true;
    bool clickThrough_ = false;
    bool effectiveClickThrough_ = false;
    float stateTimer_ = 0.0f;
    float nextActionTime_ = 4.0f;
    int specialPoseIdx_ = 0;

    // Mouse dragging
    bool mouseDown_ = false;
    bool dragged_ = false;
    int dragStartCursorX_ = 0, dragStartCursorY_ = 0;
    int dragStartWinX_ = 0, dragStartWinY_ = 0;

    std::mt19937 rng_;
};
