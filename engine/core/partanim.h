// Parts-based animation: a character is a set of separate rigid pieces (head,
// body, hands, feet) with nothing joining them. An animation lists where each
// piece sits at certain times and the engine blends between those poses.
//
// Rig file format (see datafile.h for the general syntax):
//
//   part <name> <box|sphere|cylinder>  <sx sy sz>  <px py pz>  <r g b>  [parent <name>] [rot rx ry rz]
//   bone <name>  <px py pz>  [parent <name>] [rot rx ry rz]   an invisible joint (meshes ride on it)
//   mesh <file>                                    meshes to draw on bones of the same name
//                                                  (more than one mesh line is fine)
//   anim <name> <duration> <loop|once>
//   key  <time> <part>  <px py pz>  <rx ry rz>
//   rot  <time> <part>  <rx ry rz>                 a key that keeps the rest position
//
// Sizes and positions are in metres; the origin is at the character's feet and
// +z is forward. Rotations are in degrees. A part's position on the "part" line
// is its rest pose, used by any animation that has no keys for that part; the
// optional "rot" sets its rest rotation (a "rot" or "key" line replaces it).
// A part with a parent is positioned relative to that parent and follows it.
#pragma once
#include <string>
#include <vector>
#include "datafile.h"
#include "math.h"
#include "renderer.h"

namespace eng {

struct PartDef {
    std::string name;
    Shape shape = Shape::Box;
    Vec3 size{1, 1, 1};
    Vec3 restPos;
    Vec3 restRot;  // degrees
    Color color;
    int parent = -1;
    bool visible = true;   // false for bones: they are drawn only through meshes
};

struct PartPose {
    Vec3 pos;
    Quat rot;  // keys are written in degrees and turned into this on load
};

struct AnimKey {
    float time = 0;
    PartPose pose;
};

struct Anim {
    std::string name;
    float duration = 1.0f;
    bool loop = true;
    std::vector<std::vector<AnimKey>> tracks; // one list of keys per part
};

class Rig {
public:
    std::vector<PartDef> parts;
    std::vector<Anim> anims;
    // From the "mesh" lines, resolved relative to the file each line is in.
    std::vector<std::string> meshFiles;

    // Returns false and fills error if the file has a mistake.
    bool load(const DataFile& file, std::string* error = nullptr);
    int findPart(const std::string& name) const;
    int findAnim(const std::string& name) const;
    void sample(int anim, float time, std::vector<PartPose>& out) const;
};

// Plays animations from a Rig and cross-fades when the animation changes.
class Animator {
public:
    float blendTime = 0.12f;

    void setRig(const Rig* rig);
    // Switches animation with a cross-fade. Playing the current animation again
    // does nothing unless restart is true.
    void play(const std::string& name, bool restart = false);
    void update(float dt, float speed = 1.0f);
    const std::string& current() const { return currentName_; }
    const std::vector<PartPose>& pose() const { return pose_; }
    // World transform for each part (including its size), given the character's root.
    void matrices(const Mat4& root, std::vector<Mat4>& out) const { matrices(root, out, 1.0f); }
    // The same, alpha (0..1) of the way from the pose at the last snapshot()
    // to the current one: draw with the engine's alpha so poses move smoothly
    // between fixed steps at any frame rate.
    void matrices(const Mat4& root, std::vector<Mat4>& out, float alpha) const;
    // Remember the current pose as the previous one. Call at the start of
    // each fixed step, before update() (or instead of it, when frozen).
    void snapshot() { prev_ = pose_; }
    // True when drawing would start from the pose held now. A rig change
    // leaves this true so one frame cannot blend in the pose of the rig
    // this animator just left.
    bool poseSettled() const;

private:
    const Rig* rig_ = nullptr;
    int anim_ = -1;
    std::string currentName_;
    float time_ = 0;
    float blend_ = 1.0f;
    std::vector<PartPose> pose_, from_, sampled_, prev_;
    mutable std::vector<Mat4> frames_;   // scratch for matrices(), kept to avoid allocating every call
};

} // namespace eng
