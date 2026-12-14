#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "SpineRenderer.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <limits>

// Required by spine-cpp runtime
namespace spine {
SpineExtension *getDefaultExtension() {
    return new DefaultSpineExtension();
}
} // namespace spine

void GLTextureLoader::load(spine::AtlasPage &page, const spine::String &path) {
    int w = 0, h = 0, channels = 0;
    stbi_set_flip_vertically_on_load(0);
    unsigned char *data = stbi_load(path.buffer(), &w, &h, &channels, 4);
    if (!data) {
        std::cerr << "[Spine] Failed to load texture: " << path.buffer() << std::endl;
        return;
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glBindTexture(GL_TEXTURE_2D, 0);

    stbi_image_free(data);

    page.setRendererObject(reinterpret_cast<void *>(static_cast<uintptr_t>(tex)));
    page.width = w;
    page.height = h;
}

void GLTextureLoader::unload(void *texture) {
    if (!texture) return;
    GLuint tex = static_cast<GLuint>(reinterpret_cast<uintptr_t>(texture));
    if (tex != 0) {
        glDeleteTextures(1, &tex);
    }
}

SpineRenderer::~SpineRenderer() {
    unload();
}

void SpineRenderer::unload() {
    animBounds_.clear();
    normalBounds_ = AnimBounds{};
    state_.reset();
    skeleton_.reset();
    stateData_.reset();
    skeletonData_.reset();
    atlas_.reset();
}

bool SpineRenderer::load(const std::string &atlasPath, const std::string &skelPath, float baseScale) {
    unload();

    atlas_ = std::make_unique<spine::Atlas>(atlasPath.c_str(), &textureLoader_);
    if (atlas_->getPages().size() == 0) {
        std::cerr << "[Spine] Failed to load atlas: " << atlasPath << std::endl;
        unload();
        return false;
    }

    spine::SkeletonBinary binary(atlas_.get());
    binary.setScale(baseScale);
    spine::SkeletonData *rawData = binary.readSkeletonDataFile(skelPath.c_str());
    if (!rawData) {
        std::cerr << "[Spine] Failed to load skeleton: " << skelPath
                  << " (" << binary.getError().buffer() << ")" << std::endl;
        unload();
        return false;
    }

    skeletonData_.reset(rawData);
    stateData_ = std::make_unique<spine::AnimationStateData>(skeletonData_.get());
    stateData_->setDefaultMix(0.25f);

    skeleton_ = std::make_unique<spine::Skeleton>(skeletonData_.get());
    state_ = std::make_unique<spine::AnimationState>(stateData_.get());

    computeAllAnimationBounds();

    return true;
}

void SpineRenderer::computeAllAnimationBounds() {
    animBounds_.clear();
    normalBounds_ = AnimBounds{};
    if (!skeletonData_) return;

    spine::Skeleton tmpSkel(skeletonData_.get());
    spine::AnimationStateData tmpStateData(skeletonData_.get());
    spine::AnimationState tmpState(&tmpStateData);
    spine::Vector<float> verts;

    auto &anims = skeletonData_->getAnimations();
    bool hasNormal = false;
    AnimBounds normalUnion{1e9f, -1e9f, 1e9f, -1e9f};

    for (size_t i = 0; i < anims.size(); ++i) {
        spine::Animation *anim = anims[i];
        std::string name = anim->getName().buffer();

        tmpSkel.setToSetupPose();
        tmpState.clearTracks();
        tmpState.setAnimation(0, anim, false);

        float dur = anim->getDuration();
        int steps = std::clamp(static_cast<int>(dur * 30.0f), 1, 240);
        float minX = std::numeric_limits<float>::max();
        float maxX = std::numeric_limits<float>::lowest();
        float minY = std::numeric_limits<float>::max();
        float maxY = std::numeric_limits<float>::lowest();
        bool valid = false;

        for (int k = 0; k <= steps; ++k) {
            tmpState.update(k == 0 ? 0.0f : (dur / static_cast<float>(steps)));
            tmpState.apply(tmpSkel);
            tmpSkel.updateWorldTransform();

            float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
            tmpSkel.getBounds(x, y, w, h, verts);
            if (w > 0.0f && h > 0.0f) {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x + w);
                minY = std::min(minY, y);
                maxY = std::max(maxY, y + h);
                valid = true;
            }
        }

        if (valid) {
            AnimBounds b{minX, maxX, minY, maxY};
            animBounds_[name] = b;
            if (name == "Default" || name == "Relax" || name == "Move" || name == "Interact") {
                normalUnion.minX = std::min(normalUnion.minX, b.minX);
                normalUnion.maxX = std::max(normalUnion.maxX, b.maxX);
                normalUnion.minY = std::min(normalUnion.minY, b.minY);
                normalUnion.maxY = std::max(normalUnion.maxY, b.maxY);
                hasNormal = true;
            }
        }
    }

    if (hasNormal) {
        normalBounds_ = normalUnion;
    } else if (!animBounds_.empty()) {
        normalBounds_ = animBounds_.begin()->second;
    }
}

AnimBounds SpineRenderer::getAnimationBounds(const std::string &name) const {
    auto it = animBounds_.find(name);
    if (it != animBounds_.end()) {
        return it->second;
    }
    return normalBounds_;
}

AnimBounds SpineRenderer::getNormalBounds() const {
    return normalBounds_;
}

void SpineRenderer::update(float dt) {
    if (!skeleton_ || !state_) return;
    state_->update(dt);
    state_->apply(*skeleton_);
    skeleton_->updateWorldTransform();
}

bool SpineRenderer::hasAnimation(const std::string &name) const {
    return skeletonData_ && skeletonData_->findAnimation(name.c_str()) != nullptr;
}

bool SpineRenderer::setAnimation(const std::string &name, bool loop) {
    if (!hasAnimation(name) || !state_) return false;
    state_->setAnimation(0, name.c_str(), loop);
    return true;
}

void SpineRenderer::addAnimation(const std::string &name, bool loop, float delay) {
    if (!hasAnimation(name) || !state_) return;
    state_->addAnimation(0, name.c_str(), loop, delay);
}

std::string SpineRenderer::currentAnimation() const {
    if (!state_) return "";
    spine::TrackEntry *entry = state_->getCurrent(0);
    if (!entry || !entry->getAnimation()) return "";
    return entry->getAnimation()->getName().buffer();
}

std::vector<std::string> SpineRenderer::listAnimations() const {
    std::vector<std::string> names;
    if (!skeletonData_) return names;
    auto &anims = skeletonData_->getAnimations();
    for (size_t i = 0; i < anims.size(); ++i) {
        names.emplace_back(anims[i]->getName().buffer());
    }
    return names;
}

static void applyBlendMode(spine::BlendMode mode) {
    // Arknights Spine PNG textures use premultiplied alpha (PMA)
    switch (mode) {
    case spine::BlendMode_Additive:
        glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
        break;
    case spine::BlendMode_Multiply:
        glBlendFuncSeparate(GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case spine::BlendMode_Screen:
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_COLOR, GL_ONE, GL_ONE_MINUS_SRC_COLOR);
        break;
    case spine::BlendMode_Normal:
    default:
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        break;
    }
}

void SpineRenderer::render(int viewportW, int viewportH, float posX, float posY, float scale, bool facingRight) {
    if (!skeleton_) return;

    skeleton_->setPosition(posX, posY);
    skeleton_->setScaleX(facingRight ? scale : -scale);
    skeleton_->setScaleY(scale);
    skeleton_->updateWorldTransform();

    glViewport(0, 0, viewportW, viewportH);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, static_cast<double>(viewportW), 0.0, static_cast<double>(viewportH), -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glEnable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);

    static unsigned short quadIndices[6] = {0, 1, 2, 2, 3, 0};
    spine::Vector<unsigned short> quadIndexVec;
    quadIndexVec.setSize(6, 0);
    for (int k = 0; k < 6; ++k) quadIndexVec[k] = quadIndices[k];

    spine::Color &skelColor = skeleton_->getColor();
    auto &drawOrder = skeleton_->getDrawOrder();

    for (size_t i = 0; i < drawOrder.size(); ++i) {
        spine::Slot *slot = drawOrder[i];
        spine::Attachment *attachment = slot->getAttachment();
        if (!attachment) {
            clipper_.clipEnd(*slot);
            continue;
        }

        if (attachment->getRTTI().isExactly(spine::ClippingAttachment::rtti)) {
            auto *clip = static_cast<spine::ClippingAttachment *>(attachment);
            clipper_.clipStart(*slot, clip);
            continue;
        }

        spine::Vector<float> *uvs = nullptr;
        spine::Vector<unsigned short> *indices = nullptr;
        GLuint texture = 0;
        spine::Color attachColor(1, 1, 1, 1);

        if (attachment->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
            auto *region = static_cast<spine::RegionAttachment *>(attachment);
            worldVertices_.setSize(8, 0);
            region->computeWorldVertices(slot->getBone(), worldVertices_, 0, 2);
            uvs = &region->getUVs();
            indices = &quadIndexVec;
            auto *atlasRegion = static_cast<spine::AtlasRegion *>(region->getRendererObject());
            if (atlasRegion && atlasRegion->page) {
                texture = static_cast<GLuint>(reinterpret_cast<uintptr_t>(atlasRegion->page->getRendererObject()));
            }
            attachColor = region->getColor();
        } else if (attachment->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
            auto *mesh = static_cast<spine::MeshAttachment *>(attachment);
            size_t len = mesh->getWorldVerticesLength();
            worldVertices_.setSize(len, 0);
            mesh->computeWorldVertices(*slot, 0, len, worldVertices_, 0, 2);
            uvs = &mesh->getUVs();
            indices = &mesh->getTriangles();
            auto *atlasRegion = static_cast<spine::AtlasRegion *>(mesh->getRendererObject());
            if (atlasRegion && atlasRegion->page) {
                texture = static_cast<GLuint>(reinterpret_cast<uintptr_t>(atlasRegion->page->getRendererObject()));
            }
            attachColor = mesh->getColor();
        } else {
            clipper_.clipEnd(*slot);
            continue;
        }

        if (texture == 0 || !uvs || !indices) {
            clipper_.clipEnd(*slot);
            continue;
        }

        spine::Color &slotColor = slot->getColor();
        float a = skelColor.a * slotColor.a * attachColor.a;
        // Premultiplied RGB
        float r = skelColor.r * slotColor.r * attachColor.r * a;
        float g = skelColor.g * slotColor.g * attachColor.g * a;
        float b = skelColor.b * slotColor.b * attachColor.b * a;

        spine::Vector<float> *drawVerts = &worldVertices_;
        spine::Vector<float> *drawUVs = uvs;
        spine::Vector<unsigned short> *drawIndices = indices;

        if (clipper_.isClipping()) {
            clipper_.clipTriangles(worldVertices_, *indices, *uvs, 2);
            drawVerts = &clipper_.getClippedVertices();
            drawUVs = &clipper_.getClippedUVs();
            drawIndices = &clipper_.getClippedTriangles();
        }

        applyBlendMode(slot->getData().getBlendMode());
        glBindTexture(GL_TEXTURE_2D, texture);
        glColor4f(r, g, b, a);

        glBegin(GL_TRIANGLES);
        for (size_t j = 0; j < drawIndices->size(); ++j) {
            unsigned short idx = (*drawIndices)[j];
            size_t vIdx = static_cast<size_t>(idx) * 2;
            if (vIdx + 1 < drawVerts->size() && vIdx + 1 < drawUVs->size()) {
                glTexCoord2f((*drawUVs)[vIdx], (*drawUVs)[vIdx + 1]);
                glVertex2f((*drawVerts)[vIdx], (*drawVerts)[vIdx + 1]);
            }
        }
        glEnd();

        clipper_.clipEnd(*slot);
    }

    clipper_.clipEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
}
