#pragma once

#include <spine/spine.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct AnimBounds {
    float minX = -150.0f;
    float maxX = 150.0f;
    float minY = -18.0f;
    float maxY = 280.0f;
};

class GLTextureLoader : public spine::TextureLoader {
public:
    void load(spine::AtlasPage &page, const spine::String &path) override;
    void unload(void *texture) override;
};

class SpineRenderer {
public:
    SpineRenderer() = default;
    ~SpineRenderer();

    bool load(const std::string &atlasPath, const std::string &skelPath, float baseScale = 0.55f);
    void unload();

    void update(float dt);
    void render(int viewportW, int viewportH, float posX, float posY, float scale, bool facingRight);

    bool hasAnimation(const std::string &name) const;
    bool setAnimation(const std::string &name, bool loop);
    void addAnimation(const std::string &name, bool loop, float delay = 0.0f);
    std::string currentAnimation() const;
    std::vector<std::string> listAnimations() const;
    AnimBounds getAnimationBounds(const std::string &name) const;
    AnimBounds getNormalBounds() const;

private:
    void computeAllAnimationBounds();

    GLTextureLoader textureLoader_;
    std::unique_ptr<spine::Atlas> atlas_;
    std::unique_ptr<spine::SkeletonData> skeletonData_;
    std::unique_ptr<spine::AnimationStateData> stateData_;
    std::unique_ptr<spine::Skeleton> skeleton_;
    std::unique_ptr<spine::AnimationState> state_;
    spine::SkeletonClipping clipper_;
    spine::Vector<float> worldVertices_;
    std::unordered_map<std::string, AnimBounds> animBounds_;
    AnimBounds normalBounds_;
};
