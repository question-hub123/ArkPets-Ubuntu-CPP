#include "PetApp.hpp"
#include "X11Helper.hpp"

#include <GL/gl.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <thread>
#include <unordered_map>

namespace fs = std::filesystem;

PetApp::PetApp(const PetConfig &cfg)
    : cfg_(cfg), rng_(std::random_device{}()) {}

void PetApp::discoverSkins() {
    skins_.clear();

    const std::unordered_map<std::string, std::pair<int, std::string>> knownSkins = {
        {"1019_siege2_epoque#50", {0, "维娜·维多利亚 - 时代/XLIX"}},
        {"1019_siege2",           {1, "维娜·维多利亚 - 默认服装"}},
        {"112_siege",             {2, "推进之王 - 默认服装"}},
        {"112_siege_wild#2",      {3, "推进之王 - 生命之地/II"}},
        {"112_siege_striker#2",   {4, "推进之王 - 雷神推进者/II"}},
    };

    fs::path root(cfg_.modelsDir);
    if (!fs::exists(root) || !fs::is_directory(root)) {
        // Fallback: resolve relative to executable directory (helps when double-clicked from file manager)
        std::error_code exeEc;
        fs::path exePath = fs::read_symlink("/proc/self/exe", exeEc);
        if (!exeEc && !exePath.empty()) {
            fs::path candidate = exePath.parent_path() / cfg_.modelsDir;
            if (fs::exists(candidate) && fs::is_directory(candidate)) {
                root = candidate;
                cfg_.modelsDir = root.string();
            }
        }
    }
    if (!fs::exists(root) || !fs::is_directory(root)) {
        std::cerr << "[Error] Models directory not found: " << root << std::endl;
        return;
    }

    auto scanDir = [&](const fs::path &dir, const std::string &folderName) {
        std::vector<fs::path> skelFiles;
        std::vector<fs::path> atlasFiles;
        std::error_code ec;
        for (const auto &entry : fs::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            auto ext = entry.path().extension().string();
            if (ext == ".skel") {
                skelFiles.push_back(entry.path());
            } else if (ext == ".atlas") {
                atlasFiles.push_back(entry.path());
            }
        }
        std::sort(skelFiles.begin(), skelFiles.end());

        for (const auto &skel : skelFiles) {
            fs::path atlas = skel;
            atlas.replace_extension(".atlas");
            if (!fs::exists(atlas)) {
                if (atlasFiles.size() == 1) {
                    atlas = atlasFiles[0];
                } else {
                    continue;
                }
            }

            std::string id = folderName.empty() ? skel.stem().string()
                             : (skelFiles.size() > 1 ? (folderName + "/" + skel.stem().string()) : folderName);
            std::string label = id;
            auto it = knownSkins.find(id);
            if (it != knownSkins.end()) {
                label = it->second.second;
            }
            skins_.push_back({id, label, atlas.string(), skel.string()});
        }
    };

    // Scan direct subdirectories of modelsDir
    std::vector<fs::path> subdirs;
    std::error_code ec;
    for (const auto &entry : fs::directory_iterator(root, ec)) {
        if (entry.is_directory(ec)) {
            subdirs.push_back(entry.path());
        }
    }
    std::sort(subdirs.begin(), subdirs.end());
    for (const auto &sub : subdirs) {
        scanDir(sub, sub.filename().string());
    }

    // Also allow placing .skel/.atlas directly inside modelsDir
    scanDir(root, "");

    // Keep known skins in their original order first, then sort newly added skins by id
    std::sort(skins_.begin(), skins_.end(), [&](const SkinEntry &a, const SkinEntry &b) {
        auto ita = knownSkins.find(a.id);
        auto itb = knownSkins.find(b.id);
        bool knownA = (ita != knownSkins.end());
        bool knownB = (itb != knownSkins.end());
        if (knownA && knownB) return ita->second.first < itb->second.first;
        if (knownA != knownB) return knownA;
        return a.id < b.id;
    });
}

PetApp::~PetApp() {
    contextMenu_.close();
    renderer_.unload();
    if (window_) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
    }
    glfwTerminate();
}

bool PetApp::init() {
    if (!glfwInit()) {
        std::cerr << "[Error] Failed to initialize GLFW." << std::endl;
        return false;
    }

    // Query primary monitor workarea
    GLFWmonitor *primary = glfwGetPrimaryMonitor();
    if (primary) {
        glfwGetMonitorWorkarea(primary, &monX_, &monY_, &monW_, &monH_);
    }

    // OpenGL 2.1 compatibility context (zero GLAD/GLEW dependency on Linux)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
    glfwWindowHint(GLFW_FLOATING, GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    winW_ = static_cast<int>(300.0f * cfg_.scale);
    winH_ = static_cast<int>(300.0f * cfg_.scale);

    window_ = glfwCreateWindow(winW_, winH_, "SiegePet", nullptr, nullptr);
    if (!window_) {
        std::cerr << "[Error] Failed to create transparent GLFW window." << std::endl;
        return false;
    }

    glfwMakeContextCurrent(window_);
    glfwSwapInterval(0); // We do our own clean frame pacing
    glfwSetWindowUserPointer(window_, this);
    glfwSetMouseButtonCallback(window_, &PetApp::onMouseButton);
    glfwSetKeyCallback(window_, &PetApp::onKey);
    glfwSetScrollCallback(window_, &PetApp::onScroll);

    X11Helper::applyPetWindowHints(window_);

    // Start near bottom-left of workarea
    winX_ = static_cast<float>(monX_ + monW_ * 0.2f);
    winY_ = static_cast<float>(monY_ + monH_ - winH_ - cfg_.marginBottom);
    glfwSetWindowPos(window_, static_cast<int>(winX_), static_cast<int>(winY_));

    discoverSkins();
    if (skins_.empty()) {
        std::cerr << "[Error] No valid Spine models (.skel + .atlas) found in: " << cfg_.modelsDir << std::endl;
        return false;
    }

    int startSkin = std::clamp(cfg_.skinIndex, 0, static_cast<int>(skins_.size()) - 1);
    if (!loadSkin(startSkin)) {
        return false;
    }

    printControls();
    return true;
}

bool PetApp::loadSkin(int index) {
    if (index < 0 || index >= static_cast<int>(skins_.size())) return false;
    const auto &skin = skins_[index];

    if (!fs::exists(skin.atlasPath) || !fs::exists(skin.skelPath)) {
        std::cerr << "[Error] Missing model files for: " << skin.id << std::endl;
        return false;
    }

    if (!renderer_.load(skin.atlasPath, skin.skelPath, 0.55f)) {
        return false;
    }

    currentSkin_ = index;
    specialPoseIdx_ = 0;
    enterIdle();

    std::cout << "[Skin] Loaded [" << (index + 1) << "/" << skins_.size() << "] "
              << skin.label << " (" << skin.id << ")" << std::endl;
    return true;
}

void PetApp::printControls() const {
    std::cout << "\n=== ArkPets-Ubuntu-CPP ===\n"
              << "已扫描到 " << skins_.size() << " 个模型 (目录: " << cfg_.modelsDir << "):\n";
    for (size_t i = 0; i < skins_.size(); ++i) {
        std::cout << "  [" << (i + 1) << "] " << skins_[i].label << "\n";
    }
    std::cout << "----------------------------------------------------\n"
              << "  左键单击        : 互动 (Interact)\n"
              << "  左键拖动        : 拎起移动，松手重力落下\n"
              << "  右键单击        : 打开功能菜单 (换模型/切动作/缩放/退出)\n"
              << "  [ / ]           : 切换上一套 / 下一套模型\n"
              << "  数字键 1 ~ 9    : 直接选择前 9 套模型\n"
              << "  W               : 开关自动散步\n"
              << "  S               : 切换特殊动作 (Sit / Sleep / Special)\n"
              << "  F               : 翻转朝向\n"
              << "  滚轮 或 +/-     : 缩放大小\n"
              << "  T               : 开关鼠标穿透 (穿透时按住 Alt 可临时拖动或右键菜单)\n"
              << "  Q / Esc         : 退出\n"
              << "====================================================\n" << std::endl;
}

void PetApp::enterIdle() {
    state_ = State::Idle;
    stateTimer_ = 0.0f;
    velX_ = 0.0f;
    std::uniform_real_distribution<float> dist(3.5f, 8.5f);
    nextActionTime_ = dist(rng_);

    fitWindowToBounds(renderer_.getNormalBounds());

    if (!renderer_.setAnimation("Relax", true)) {
        renderer_.setAnimation("Default", true);
    }
}

void PetApp::enterWalk(bool right) {
    state_ = State::Walk;
    stateTimer_ = 0.0f;
    facingRight_ = right;
    std::uniform_real_distribution<float> dist(2.0f, 5.0f);
    nextActionTime_ = dist(rng_);

    if (!renderer_.setAnimation("Move", true)) {
        renderer_.setAnimation("Relax", true);
    }
}

void PetApp::triggerInteract() {
    if (state_ == State::Dragging || state_ == State::Falling) return;
    if (renderer_.hasAnimation("Interact")) {
        state_ = State::Interact;
        stateTimer_ = 0.0f;
        renderer_.setAnimation("Interact", false);
        renderer_.addAnimation("Relax", true, 0.0f);
    }
}

void PetApp::cycleSpecialPose() {
    const std::vector<std::string> candidates = {"Special", "Sit", "Sleep"};
    std::vector<std::string> available;
    for (const auto &c : candidates) {
        if (renderer_.hasAnimation(c)) available.push_back(c);
    }
    if (available.empty()) return;

    if (state_ == State::SpecialPose && specialPoseIdx_ >= static_cast<int>(available.size())) {
        specialPoseIdx_ = 0;
        enterIdle();
        return;
    }

    const std::string &anim = available[specialPoseIdx_ % available.size()];
    specialPoseIdx_++;
    state_ = State::SpecialPose;
    stateTimer_ = 0.0f;
    velX_ = 0.0f;
    AnimBounds normal = renderer_.getNormalBounds();
    AnimBounds pose = renderer_.getAnimationBounds(anim);
    AnimBounds combined{
        std::min(normal.minX, pose.minX),
        std::max(normal.maxX, pose.maxX),
        std::min(normal.minY, pose.minY),
        std::max(normal.maxY, pose.maxY)
    };
    fitWindowToBounds(combined);
    renderer_.setAnimation(anim, true);
    std::cout << "[Pose] " << anim << std::endl;
}

void PetApp::playAnimationFromMenu(const std::string &animName) {
    if (!renderer_.hasAnimation(animName)) return;

    if (animName == "Relax" || animName == "Default") {
        enterIdle();
        renderer_.setAnimation(animName, true);
    } else if (animName == "Interact") {
        fitWindowToBounds(renderer_.getNormalBounds());
        triggerInteract();
    } else {
        state_ = State::SpecialPose;
        stateTimer_ = 0.0f;
        velX_ = 0.0f;
        AnimBounds normal = renderer_.getNormalBounds();
        AnimBounds pose = renderer_.getAnimationBounds(animName);
        AnimBounds combined{
            std::min(normal.minX, pose.minX),
            std::max(normal.maxX, pose.maxX),
            std::min(normal.minY, pose.minY),
            std::max(normal.maxY, pose.maxY)
        };
        fitWindowToBounds(combined);
        renderer_.setAnimation(animName, true);
    }
    std::cout << "[Anim] " << animName << std::endl;
}

void PetApp::openContextMenu() {
    MenuState ms;
    ms.allowWalk = cfg_.allowWalk;
    ms.clickThrough = clickThrough_;
    ms.scale = cfg_.scale;
    X11Helper::getGlobalCursorPos(window_, ms.cursorX, ms.cursorY);

    for (size_t i = 0; i < skins_.size(); ++i) {
        ms.skins.push_back({static_cast<int>(i), skins_[i].label, static_cast<int>(i) == currentSkin_});
    }

    static const std::unordered_map<std::string, std::string> animLabels = {
        {"Relax",    "待机 (Relax)"},
        {"Move",     "行走 (Move)"},
        {"Interact", "互动 (Interact)"},
        {"Sit",      "坐下 (Sit)"},
        {"Sleep",    "睡觉 (Sleep)"},
        {"Special",  "特殊动作 (Special)"},
        {"Default",  "默认 (Default)"},
    };

    std::string curAnim = renderer_.currentAnimation();
    for (const auto &name : renderer_.listAnimations()) {
        auto it = animLabels.find(name);
        std::string label = (it != animLabels.end()) ? it->second : name;
        ms.animations.push_back({name, label, name == curAnim});
    }

    if (!contextMenu_.open(ms)) {
        std::cerr << "[Warn] Failed to open context menu." << std::endl;
    }
}

void PetApp::handleMenuAction(const std::string &action) {
    if (action == "quit") {
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
    } else if (action == "toggle_walk") {
        cfg_.allowWalk = !cfg_.allowWalk;
        if (!cfg_.allowWalk && state_ == State::Walk) enterIdle();
        std::cout << "[Walk] " << (cfg_.allowWalk ? "ON" : "OFF") << std::endl;
    } else if (action == "toggle_click_through") {
        setClickThroughEnabled(!clickThrough_);
    } else if (action == "flip") {
        facingRight_ = !facingRight_;
    } else if (action.rfind("skin:", 0) == 0) {
        try {
            int idx = std::stoi(action.substr(5));
            loadSkin(idx);
        } catch (...) {}
    } else if (action.rfind("anim:", 0) == 0) {
        playAnimationFromMenu(action.substr(5));
    } else if (action.rfind("scale_delta:", 0) == 0) {
        try {
            float delta = std::stof(action.substr(12));
            setScale(cfg_.scale + delta);
        } catch (...) {}
    } else if (action.rfind("scale_set:", 0) == 0) {
        try {
            float val = std::stof(action.substr(10));
            setScale(val);
        } catch (...) {}
    }
}

void PetApp::fitWindowToBounds(const AnimBounds &bounds) {
    const float padX = 18.0f;
    const float padTop = 18.0f;
    const float padBottom = 16.0f;

    float halfW = std::max(std::abs(bounds.minX), std::abs(bounds.maxX)) + padX;
    float bottomMargin = std::max(18.0f, -bounds.minY + padBottom);
    float topExtent = std::max(120.0f, bounds.maxY + padTop);

    baseWinW_ = std::max(220.0f, halfW * 2.0f);
    baseWinH_ = std::max(220.0f, bottomMargin + topExtent);
    baseFootMargin_ = bottomMargin;

    updateWindowSize();
}

void PetApp::setScale(float newScale) {
    newScale = std::clamp(newScale, 0.4f, 2.5f);
    if (std::abs(newScale - cfg_.scale) < 0.01f) return;

    cfg_.scale = newScale;
    updateWindowSize();
}

void PetApp::setClickThroughEnabled(bool enable) {
    clickThrough_ = enable;
    syncClickThrough();
    std::cout << "[ClickThrough] "
              << (clickThrough_ ? "ON (hold Alt to drag or right-click menu)" : "OFF")
              << std::endl;
}

void PetApp::syncClickThrough() {
    bool altHeld = clickThrough_ && X11Helper::isAltPressed(window_);
    bool desired = clickThrough_ && !altHeld && !mouseDown_;
    if (desired != effectiveClickThrough_) {
        effectiveClickThrough_ = desired;
        X11Helper::setClickThrough(window_, effectiveClickThrough_);
    }
}

void PetApp::updateWindowSize() {
    int targetW = std::clamp(static_cast<int>(std::ceil(baseWinW_ * cfg_.scale)), 120, monW_);
    int targetH = std::clamp(static_cast<int>(std::ceil(baseWinH_ * cfg_.scale)), 120, monH_);
    if (targetW == winW_ && targetH == winH_) return;

    float oldBottom = winY_ + static_cast<float>(winH_);
    float oldCenterX = winX_ + static_cast<float>(winW_) * 0.5f;

    winW_ = targetW;
    winH_ = targetH;
    glfwSetWindowSize(window_, winW_, winH_);

    winX_ = oldCenterX - static_cast<float>(winW_) * 0.5f;
    winY_ = oldBottom - static_cast<float>(winH_);

    float minX = static_cast<float>(monX_);
    float maxX = static_cast<float>(monX_ + monW_ - winW_);
    float minY = static_cast<float>(monY_);
    float maxY = static_cast<float>(monY_ + monH_ - winH_ - cfg_.marginBottom);
    winX_ = std::clamp(winX_, minX, std::max(minX, maxX));
    winY_ = std::clamp(winY_, minY, std::max(minY, maxY));

    glfwSetWindowPos(window_, static_cast<int>(winX_), static_cast<int>(winY_));
}

void PetApp::updateAI(float dt) {
    stateTimer_ += dt;

    if (state_ == State::Interact) {
        if (renderer_.currentAnimation() == "Relax" || stateTimer_ > 3.0f) {
            enterIdle();
        }
        return;
    }

    if (state_ == State::Idle) {
        if (cfg_.allowWalk && stateTimer_ >= nextActionTime_) {
            std::uniform_int_distribution<int> dirDist(0, 1);
            bool goRight = (dirDist(rng_) == 1);
            if (winX_ <= monX_ + 40) goRight = true;
            if (winX_ + winW_ >= monX_ + monW_ - 40) goRight = false;
            enterWalk(goRight);
        }
    } else if (state_ == State::Walk) {
        float speed = 45.0f * cfg_.scale;
        winX_ += (facingRight_ ? speed : -speed) * dt;

        float minX = static_cast<float>(monX_);
        float maxX = static_cast<float>(monX_ + monW_ - winW_);
        if (winX_ < minX) {
            winX_ = minX;
            facingRight_ = true;
        } else if (winX_ > maxX) {
            winX_ = maxX;
            facingRight_ = false;
        }

        glfwSetWindowPos(window_, static_cast<int>(winX_), static_cast<int>(winY_));

        if (stateTimer_ >= nextActionTime_) {
            enterIdle();
        }
    }
}

void PetApp::updatePhysics(float dt) {
    float floorY = static_cast<float>(monY_ + monH_ - winH_ - cfg_.marginBottom);

    if (mouseDown_) {
        int curX = 0, curY = 0;
        if (X11Helper::getGlobalCursorPos(window_, curX, curY)) {
            int dx = curX - dragStartCursorX_;
            int dy = curY - dragStartCursorY_;
            if (!dragged_ && (std::abs(dx) > 5 || std::abs(dy) > 5)) {
                dragged_ = true;
                state_ = State::Dragging;
                if (!renderer_.setAnimation("Move", true)) {
                    renderer_.setAnimation("Relax", true);
                }
            }
            if (dragged_) {
                winX_ = static_cast<float>(dragStartWinX_ + dx);
                winY_ = static_cast<float>(dragStartWinY_ + dy);
                glfwSetWindowPos(window_, static_cast<int>(winX_), static_cast<int>(winY_));
            }
        }
        return;
    }

    if (state_ == State::Falling || winY_ < floorY - 1.0f) {
        state_ = State::Falling;
        const float gravity = 1200.0f;
        velY_ += gravity * dt;
        winY_ += velY_ * dt;

        if (winY_ >= floorY) {
            winY_ = floorY;
            velY_ = 0.0f;
            enterIdle();
        }
        glfwSetWindowPos(window_, static_cast<int>(winX_), static_cast<int>(winY_));
    }
}

void PetApp::run() {
    using clock = std::chrono::steady_clock;
    auto prevTime = clock::now();
    const auto frameDuration = std::chrono::microseconds(1000000 / std::max(15, cfg_.fps));

    while (!glfwWindowShouldClose(window_)) {
        auto frameStart = clock::now();
        float dt = std::chrono::duration<float>(frameStart - prevTime).count();
        prevTime = frameStart;
        dt = std::min(dt, 0.05f); // clamp large spikes

        glfwPollEvents();
        syncClickThrough();
        std::string menuAction;
        if (contextMenu_.pollAction(menuAction)) {
            handleMenuAction(menuAction);
        }
        updatePhysics(dt);
        if (state_ != State::Dragging && state_ != State::Falling) {
            updateAI(dt);
        }

        renderer_.update(dt);

        int fbW = 0, fbH = 0;
        glfwGetFramebufferSize(window_, &fbW, &fbH);
        float dpiScale = (winW_ > 0) ? (static_cast<float>(fbW) / static_cast<float>(winW_)) : 1.0f;

        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        float footMargin = baseFootMargin_ * cfg_.scale * dpiScale;
        renderer_.render(fbW, fbH,
                         static_cast<float>(fbW) * 0.5f,
                         footMargin,
                         cfg_.scale * dpiScale,
                         facingRight_);

        glfwSwapBuffers(window_);

        auto elapsed = clock::now() - frameStart;
        if (elapsed < frameDuration) {
            std::this_thread::sleep_for(frameDuration - elapsed);
        }
    }
}

void PetApp::onMouseButton(GLFWwindow *win, int button, int action, int) {
    if (auto *app = static_cast<PetApp *>(glfwGetWindowUserPointer(win))) {
        app->handleMouseButton(button, action);
    }
}

void PetApp::onKey(GLFWwindow *win, int key, int, int action, int) {
    if (auto *app = static_cast<PetApp *>(glfwGetWindowUserPointer(win))) {
        app->handleKey(key, action);
    }
}

void PetApp::onScroll(GLFWwindow *win, double, double yoffset) {
    if (auto *app = static_cast<PetApp *>(glfwGetWindowUserPointer(win))) {
        app->handleScroll(yoffset);
    }
}

void PetApp::handleMouseButton(int button, int action) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            if (contextMenu_.isOpen()) {
                contextMenu_.close();
            }
            mouseDown_ = true;
            dragged_ = false;
            velY_ = 0.0f;
            X11Helper::getGlobalCursorPos(window_, dragStartCursorX_, dragStartCursorY_);
            int wx = 0, wy = 0;
            glfwGetWindowPos(window_, &wx, &wy);
            dragStartWinX_ = wx;
            dragStartWinY_ = wy;
        } else if (action == GLFW_RELEASE) {
            mouseDown_ = false;
            if (!dragged_) {
                triggerInteract();
            } else {
                state_ = State::Falling;
            }
            dragged_ = false;
        }
    } else if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_RELEASE) {
        openContextMenu();
    }
}

void PetApp::handleKey(int key, int action) {
    if (action != GLFW_PRESS) return;

    switch (key) {
    case GLFW_KEY_ESCAPE:
    case GLFW_KEY_Q:
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
        break;
    case GLFW_KEY_1:
    case GLFW_KEY_2:
    case GLFW_KEY_3:
    case GLFW_KEY_4:
    case GLFW_KEY_5:
    case GLFW_KEY_6:
    case GLFW_KEY_7:
    case GLFW_KEY_8:
    case GLFW_KEY_9:
        loadSkin(key - GLFW_KEY_1);
        break;
    case GLFW_KEY_LEFT_BRACKET:
        if (!skins_.empty()) {
            int prevSkin = (currentSkin_ - 1 + static_cast<int>(skins_.size())) % static_cast<int>(skins_.size());
            loadSkin(prevSkin);
        }
        break;
    case GLFW_KEY_RIGHT_BRACKET:
        if (!skins_.empty()) {
            int nextSkin = (currentSkin_ + 1) % static_cast<int>(skins_.size());
            loadSkin(nextSkin);
        }
        break;
    case GLFW_KEY_W:
        cfg_.allowWalk = !cfg_.allowWalk;
        if (!cfg_.allowWalk && state_ == State::Walk) enterIdle();
        std::cout << "[Walk] " << (cfg_.allowWalk ? "ON" : "OFF") << std::endl;
        break;
    case GLFW_KEY_S:
        cycleSpecialPose();
        break;
    case GLFW_KEY_F:
        facingRight_ = !facingRight_;
        break;
    case GLFW_KEY_EQUAL:
    case GLFW_KEY_KP_ADD:
        setScale(cfg_.scale + 0.1f);
        break;
    case GLFW_KEY_MINUS:
    case GLFW_KEY_KP_SUBTRACT:
        setScale(cfg_.scale - 0.1f);
        break;
    case GLFW_KEY_T:
        setClickThroughEnabled(!clickThrough_);
        break;
    default:
        break;
    }
}

void PetApp::handleScroll(double yoffset) {
    setScale(cfg_.scale + static_cast<float>(yoffset) * 0.1f);
}
