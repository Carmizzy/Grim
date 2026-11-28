#include "partanim.h"
#include <algorithm>
#include <cmath>

namespace eng {

namespace {
bool fail(std::string* error, const DataLine& l, const std::string& msg) {
    if (error) *error = l.where() + ": " + msg;
    return false;
}
Vec3 vec(const DataLine& l, size_t i) { return {l.num(i), l.num(i + 1), l.num(i + 2)}; }
// Optional trailing "parent <name>" and "rot <x y z>" in any order, from token first.
bool trailing(const Rig& rig, const DataLine& l, size_t first, PartDef& p, std::string* error) {
    for (size_t i = first; i < l.size();) {
        if (l.str(i) == "parent") {
            p.parent = rig.findPart(l.str(i + 1));
            if (p.parent < 0) return fail(error, l, "parent '" + l.str(i + 1) + "' must be defined above this line");
            i += 2;
        } else if (l.str(i) == "rot") {
            if (i + 3 >= l.size()) return fail(error, l, "rot needs three angles");
            p.restRot = vec(l, i + 1);
            i += 4;
        } else {
            return fail(error, l, "unexpected '" + l.str(i) + "'");
        }
    }
    return true;
}
PartPose mix(const PartPose& a, const PartPose& b, float t) {
    return {lerp(a.pos, b.pos, t), slerp(a.rot, b.rot, t)};
}
} // namespace

int Rig::findPart(const std::string& name) const {
    for (size_t i = 0; i < parts.size(); ++i)
        if (parts[i].name == name) return static_cast<int>(i);
    return -1;
}

int Rig::findAnim(const std::string& name) const {
    for (size_t i = 0; i < anims.size(); ++i)
        if (anims[i].name == name) return static_cast<int>(i);
    return -1;
}

bool Rig::load(const DataFile& file, std::string* error) {
    parts.clear();
    anims.clear();
    meshFiles.clear();
    for (const DataLine& l : file.lines) {
        const std::string& k = l.key();
        if (k == "mesh") {
            if (l.size() < 2) return fail(error, l, "mesh needs a file name");
            meshFiles.push_back(l.path(1));
        } else if (k == "bone") {
            if (l.size() < 5) return fail(error, l, "bone needs: name px py pz [parent name]");
            PartDef p;
            p.name = l.str(1);
            p.restPos = vec(l, 2);
            p.visible = false;
            if (!trailing(*this, l, 5, p, error)) return false;
            if (findPart(p.name) >= 0) return fail(error, l, "duplicate part '" + p.name + "'");
            parts.push_back(p);
        } else if (k == "part") {
            if (l.size() < 12) return fail(error, l, "part needs: name shape sx sy sz px py pz r g b");
            PartDef p;
            p.name = l.str(1);
            std::string shape = l.str(2);
            if (shape == "box") p.shape = Shape::Box;
            else if (shape == "sphere") p.shape = Shape::Sphere;
            else if (shape == "cylinder") p.shape = Shape::Cylinder;
            else return fail(error, l, "unknown shape '" + shape + "'");
            p.size = vec(l, 3);
            p.restPos = vec(l, 6);
            p.color = {static_cast<std::uint8_t>(l.num(9)), static_cast<std::uint8_t>(l.num(10)),
                       static_cast<std::uint8_t>(l.num(11)), 255};
            if (!trailing(*this, l, 12, p, error)) return false;
            if (findPart(p.name) >= 0) return fail(error, l, "duplicate part '" + p.name + "'");
            parts.push_back(p);
        } else if (k == "anim") {
            if (l.size() < 3) return fail(error, l, "anim needs: name duration [loop|once]");
            Anim a;
            a.name = l.str(1);
            a.duration = std::max(0.001f, l.num(2, 1.0f));
            a.loop = l.str(3, "loop") != "once";
            a.tracks.resize(parts.size());
            anims.push_back(a);
        } else if (k == "key" || k == "rot") {
            if (anims.empty()) return fail(error, l, k + " appears before any anim");
            bool rotOnly = k == "rot";
            if (l.size() < (rotOnly ? 6u : 9u))
                return fail(error, l, rotOnly ? "rot needs: time part rx ry rz" : "key needs: time part px py pz rx ry rz");
            int part = findPart(l.str(2));
            if (part < 0) return fail(error, l, "unknown part '" + l.str(2) + "'");
            Anim& a = anims.back();
            a.tracks.resize(parts.size());
            AnimKey key;
            key.time = l.num(1);
            key.pose = rotOnly ? PartPose{parts[part].restPos, Quat::euler(vec(l, 3))}
                               : PartPose{vec(l, 3), Quat::euler(vec(l, 6))};
            a.tracks[part].push_back(key);
        } else {
            return fail(error, l, "unknown keyword '" + k + "'");
        }
    }
    for (Anim& a : anims) {
        a.tracks.resize(parts.size());
        for (auto& track : a.tracks)
            std::stable_sort(track.begin(), track.end(),
                             [](const AnimKey& x, const AnimKey& y) { return x.time < y.time; });
    }
    return true;
}

void Rig::sample(int anim, float time, std::vector<PartPose>& out) const {
    out.resize(parts.size());
    for (size_t p = 0; p < parts.size(); ++p) {
        out[p] = {parts[p].restPos, Quat::euler(parts[p].restRot)};
        if (anim < 0 || anim >= static_cast<int>(anims.size())) continue;
        const Anim& a = anims[anim];
        const std::vector<AnimKey>& keys = a.tracks[p];
        if (keys.empty()) continue;
        if (keys.size() == 1) { out[p] = keys[0].pose; continue; }

        const AnimKey* k0 = nullptr;
        const AnimKey* k1 = nullptr;
        float t0 = 0, t1 = 0;
        if (time < keys.front().time || time >= keys.back().time) {
            // Outside the keyed range: a looping animation blends from its last
            // key round to its first; a one-shot holds the nearest key.
            if (!a.loop) { out[p] = time < keys.front().time ? keys.front().pose : keys.back().pose; continue; }
            k0 = &keys.back();
            k1 = &keys.front();
            t0 = keys.back().time;
            t1 = keys.front().time + a.duration;
            if (time < keys.front().time) time += a.duration;
        } else {
            for (size_t i = 0; i + 1 < keys.size(); ++i)
                if (time >= keys[i].time && time < keys[i + 1].time) {
                    k0 = &keys[i]; k1 = &keys[i + 1];
                    t0 = k0->time; t1 = k1->time;
                    break;
                }
        }
        float span = t1 - t0;
        float t = span > 1e-6f ? clampf((time - t0) / span, 0.0f, 1.0f) : 0.0f;
        out[p] = mix(k0->pose, k1->pose, t);
    }
}

void Animator::setRig(const Rig* rig) {
    rig_ = rig;
    anim_ = -1;
    currentName_.clear();
    time_ = 0;
    blend_ = 1.0f;
    pose_.clear();
    if (rig_) rig_->sample(-1, 0, pose_);
    from_ = pose_;
    // Nothing of the previous rig should linger into the next draw.
    prev_ = pose_;
}

bool Animator::poseSettled() const {
    if (prev_.size() != pose_.size()) return false;
    for (size_t i = 0; i < pose_.size(); ++i) {
        Vec3 d = prev_[i].pos - pose_[i].pos;
        if (d.x * d.x + d.y * d.y + d.z * d.z > 1e-8f) return false;
        const Quat& a = prev_[i].rot;
        const Quat& b = pose_[i].rot;
        float dot = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
        if (std::fabs(dot) < 0.9999f) return false;
    }
    return true;
}

void Animator::play(const std::string& name, bool restart) {
    if (!rig_ || (name == currentName_ && !restart)) return;
    int next = rig_->findAnim(name);
    if (next < 0) return;
    from_ = pose_; // cross-fade from whatever is on screen now
    blend_ = 0;
    anim_ = next;
    currentName_ = name;
    time_ = 0;
}

void Animator::update(float dt, float speed) {
    if (!rig_) return;
    if (anim_ >= 0) {
        const Anim& a = rig_->anims[anim_];
        time_ += dt * speed;
        if (a.loop) time_ = std::fmod(time_, a.duration);
        else time_ = std::min(time_, a.duration);
    }
    rig_->sample(anim_, time_, sampled_);
    blend_ = blendTime > 0 ? std::min(1.0f, blend_ + dt / blendTime) : 1.0f;
    pose_.resize(sampled_.size());
    from_.resize(sampled_.size());
    for (size_t i = 0; i < sampled_.size(); ++i) pose_[i] = mix(from_[i], sampled_[i], blend_);
}

void Animator::matrices(const Mat4& root, std::vector<Mat4>& out, float alpha) const {
    out.clear();
    if (!rig_) return;
    std::vector<Mat4>& frames = frames_; // position and rotation, no size
    frames.resize(rig_->parts.size());
    out.resize(rig_->parts.size());
    bool between = alpha < 1.0f && prev_.size() == pose_.size();
    for (size_t i = 0; i < rig_->parts.size(); ++i) {
        const PartDef& def = rig_->parts[i];
        PartPose p = i < pose_.size() ? pose_[i] : PartPose{def.restPos, Quat::euler(def.restRot)};
        if (between) {
            p.pos = lerp(prev_[i].pos, p.pos, alpha);
            p.rot = slerp(prev_[i].rot, p.rot, alpha);
        }
        const Mat4& parent = def.parent >= 0 ? frames[def.parent] : root;
        frames[i] = parent * Mat4::translate(p.pos) * p.rot.toMat4();
        out[i] = frames[i] * Mat4::scale(def.size);
    }
}

} // namespace eng
