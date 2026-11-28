// Draws frames of a rig's animation into one image, using the engine's own
// animation code and a small software renderer. Handy for checking poses on a
// machine with no window, and for making contact sheets of an animation.
//
//   rig_preview <rig.txt> <anim> <out.ppm> <yaw> <pitch> <time> [time...]
//
// Optional environment variables: PREVIEW_DIST (camera distance, default 5.2),
// PREVIEW_TARGET_X and PREVIEW_TARGET_Y (point looked at, default 0 and 1),
// PREVIEW_FOCUS (name of a bone or part to look at instead).
// yaw and pitch are the camera angle in degrees (yaw 0 looks at the
// character's front). Each time becomes one picture, side by side.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../engine/core/partanim.h"
#include "../engine/core/rig_model.h"

#include "soft_renderer.h"
using namespace preview;


int main(int argc, char** argv) {
    if (argc < 7) {
        std::fprintf(stderr, "usage: rig_preview <rig.txt> <anim> <out.ppm> <yaw> <pitch> <time> [time...]\n");
        return 2;
    }
    RigModel model;
    std::string err;
    if (!model.load(argv[1], &err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
    std::string anim = argv[2];
    if (model.rig.findAnim(anim) < 0) { std::fprintf(stderr, "no animation '%s'\n", anim.c_str()); return 1; }
    float yaw = radians(std::atof(argv[4])), pitch = radians(std::atof(argv[5]));
    std::vector<float> times;
    for (int i = 6; i < argc; ++i) times.push_back(std::atof(argv[i]));

    const int tw = 320, th = 400;
    std::vector<float> sheet(tw * times.size() * th * 3);
    for (size_t i = 0; i < times.size(); ++i) {
        SoftRenderer r(tw, th);
        const char* ty = std::getenv("PREVIEW_TARGET_Y");
        const char* td = std::getenv("PREVIEW_DIST");
        const char* tx = std::getenv("PREVIEW_TARGET_X");
        Vec3 target(tx ? std::atof(tx) : 0.0f, ty ? std::atof(ty) : 1.0f, 0);
        float dist = td ? std::atof(td) : 5.2f;
        Vec3 eye = target + Vec3(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)) * dist;
        const char* focus = std::getenv("PREVIEW_FOCUS");
        // Floor tiles, so height and facing are easy to read.
        for (int gx = -2; gx <= 2; ++gx)
            for (int gz = -2; gz <= 2; ++gz) {
                Color c = ((gx + gz) & 1) ? Color{70, 80, 74, 255} : Color{58, 66, 62, 255};
                if (gx == 0 && gz == 1) c = {90, 60, 60, 255};  // marks the way the character faces
                r.drawShape(Shape::Box, Mat4::translate({gx * 0.6f, -0.02f, gz * 0.6f}) * Mat4::scale({0.6f, 0.04f, 0.6f}), c);
            }
        Animator a;
        a.blendTime = 0;
        a.setRig(&model.rig);
        a.play(anim);
        // Step to the requested time.
        float t = 0, step = 1.0f / 240.0f;
        a.update(0);
        while (t + step <= times[i]) { a.update(step); t += step; }
        if (times[i] - t > 0) a.update(times[i] - t);
        if (focus) {  // aim at a named bone or part
            std::vector<Mat4> mats;
            a.matrices(Mat4::identity(), mats);
            int p = model.rig.findPart(focus);
            if (p >= 0) {
                Vec3 at(mats[p].m[12], mats[p].m[13], mats[p].m[14]);
                eye = eye + (at - target);
                target = at;
            }
        }
        r.setCamera(eye, target, 40);
        model.draw(r, a, Mat4::identity());
        for (int y = 0; y < th; ++y)
            for (int x = 0; x < tw; ++x)
                for (int k = 0; k < 3; ++k)
                    sheet[((y * tw * times.size()) + i * tw + x) * 3 + k] = r.color[(y * tw + x) * 3 + k];
    }
    FILE* f = std::fopen(argv[3], "wb");
    if (!f) return 1;
    std::fprintf(f, "P6 %d %d 255\n", int(tw * times.size()), th);
    for (float v : sheet) std::fputc(static_cast<int>(std::min(1.0f, std::max(0.0f, v)) * 255.0f + 0.5f), f);
    std::fclose(f);
    return 0;
}
