#include "autoaim/qidian_hit_effect.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace autoaim {
namespace {

constexpr double kEffectDuration = 0.62;
constexpr double kCooldown = 0.72;
constexpr int kParticleCount = 22;

float hash01(unsigned int x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return static_cast<float>(x & 0x00ffffffU) / static_cast<float>(0x01000000U);
}

cv::Scalar particleColor(int index) {
    static const cv::Scalar colors[] = {
        {255, 255, 255},  // white
        {80, 255, 255},   // yellow
        {0, 180, 255},    // orange
        {0, 70, 255},     // red-orange
    };
    return colors[index % 4];
}

void block(cv::Mat& frame, cv::Point center, int size, cv::Scalar color) {
    const int half = std::max(1, size / 2);
    const cv::Rect outer(center.x - half - 2, center.y - half - 2, size + 4, size + 4);
    const cv::Rect inner(center.x - half, center.y - half, size, size);
    const cv::Rect frame_rect(0, 0, frame.cols, frame.rows);
    if ((outer & frame_rect) == outer)
        cv::rectangle(frame, outer, {10, 10, 10}, cv::FILLED);
    if ((inner & frame_rect) == inner)
        cv::rectangle(frame, inner, color, cv::FILLED);
}

void pixelText(cv::Mat& frame, const std::string& value, cv::Point origin, cv::Scalar color,
               double scale = 0.9) {
    cv::putText(frame, value, origin, cv::FONT_HERSHEY_DUPLEX, scale, {0, 0, 0}, 6, cv::LINE_AA);
    cv::putText(frame, value, origin, cv::FONT_HERSHEY_DUPLEX, scale, color, 3, cv::LINE_AA);
}

cv::Rect clippedRect(const cv::Rect& r, const cv::Size& size) {
    return r & cv::Rect(0, 0, size.width, size.height);
}

}  // namespace

QidianHitEffect::QidianHitEffect() = default;

bool QidianHitEffect::trigger(cv::Point2f center, double now_s, int damage) {
    if (now_s - last_trigger_s_ < kCooldown) return false;

    start_s_ = now_s;
    last_trigger_s_ = now_s;
    center_ = center;
    damage_ = damage;
    ++trigger_serial_;
    particles_.clear();
    particles_.reserve(kParticleCount);

    for (int i = 0; i < kParticleCount; ++i) {
        const unsigned int seed = trigger_serial_ * 997U + static_cast<unsigned int>(i) * 131U;
        const float u1 = hash01(seed);
        const float u2 = hash01(seed + 17U);
        const float u3 = hash01(seed + 41U);
        const float angle = u1 * static_cast<float>(2.0 * 3.14159265358979323846);
        const float speed = 85.f + u2 * 190.f;

        Particle p;
        p.position = center;
        p.velocity = {std::cos(angle) * speed, std::sin(angle) * speed - 45.f};
        p.size = 5.f + u3 * 7.f;
        p.total_life = 0.30f + u2 * 0.30f;
        p.life = p.total_life;
        p.color_index = i;
        particles_.push_back(p);
    }
    return true;
}

void QidianHitEffect::update(double now_s) {
    if (last_update_s_ < 0.0) {
        last_update_s_ = now_s;
        return;
    }
    const float dt = static_cast<float>(std::max(0.0, now_s - last_update_s_));
    last_update_s_ = now_s;

    for (auto& p : particles_) {
        if (p.life <= 0.f) continue;
        p.life -= dt;
        p.velocity.y += 430.f * dt;
        p.position.x += p.velocity.x * dt;
        p.position.y += p.velocity.y * dt;
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(),
                                    [](const Particle& p) { return p.life <= 0.f; }),
                     particles_.end());
}

void QidianHitEffect::draw(cv::Mat& frame, double now_s) const {
    if (start_s_ < 0.0) return;
    const double age = now_s - start_s_;
    if (age < 0.0 || age > kEffectDuration) return;

    if (age < 0.15) {
        const int grow = static_cast<int>(12 + age * 260);
        const cv::Point c(cvRound(center_.x), cvRound(center_.y));
        const int size = std::max(5, grow / 4);
        block(frame, c, size, {255, 255, 255});
        block(frame, {c.x - grow, c.y}, size, {80, 255, 255});
        block(frame, {c.x + grow, c.y}, size, {80, 255, 255});
        block(frame, {c.x, c.y - grow}, size, {80, 255, 255});
        block(frame, {c.x, c.y + grow}, size, {80, 255, 255});
    }

    for (const auto& p : particles_) {
        const float ratio = std::clamp(p.life / p.total_life, 0.f, 1.f);
        const int size = std::max(2, static_cast<int>(p.size * (0.35f + ratio * 0.65f)));
        block(frame, {cvRound(p.position.x), cvRound(p.position.y)}, size,
              particleColor(p.color_index));
    }

    const int damage_y = cvRound(center_.y - 34.0 - age * 52.0);
    char damage_text[32];
    std::snprintf(damage_text, sizeof(damage_text), "-%d", damage_);
    pixelText(frame, damage_text, {cvRound(center_.x - 24), damage_y}, {80, 255, 255}, 0.85);
    pixelText(frame, "HIT!", {cvRound(center_.x - 36), damage_y - 30}, {255, 255, 255}, 0.72);
}

cv::Point QidianHitEffect::shakeOffset(double now_s) const {
    if (start_s_ < 0.0) return {0, 0};
    const double age = now_s - start_s_;
    if (age < 0.0 || age > 0.18) return {0, 0};
    const double remaining = 1.0 - age / 0.18;
    return {cvRound(std::sin(age * 150.0) * 5.0 * remaining),
            cvRound(std::cos(age * 119.0) * 3.0 * remaining)};
}

}  // namespace autoaim
