#pragma once

#include <opencv2/core.hpp>

#include <vector>

namespace autoaim {

// A deliberately small, deterministic Minecraft-style hit effect.
// It only draws squares and text; it never changes detections or target state.
class QidianHitEffect {
public:
    QidianHitEffect();

    bool trigger(cv::Point2f center, double now_s, int damage = 25);
    void update(double now_s);
    void draw(cv::Mat& frame, double now_s) const;
    cv::Point shakeOffset(double now_s) const;

private:
    struct Particle {
        cv::Point2f position;
        cv::Point2f velocity;
        float size = 6.f;
        float life = 0.f;
        float total_life = 0.f;
        int color_index = 0;
    };

    std::vector<Particle> particles_;
    cv::Point2f center_;
    double start_s_ = -1.0;
    double last_update_s_ = -1.0;
    double last_trigger_s_ = -10.0;
    int damage_ = 25;
    unsigned int trigger_serial_ = 0;
};

}  // namespace autoaim
