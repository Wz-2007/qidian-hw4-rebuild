// Offline armor detection with a Minecraft-style hit effect.
//
// The detector comes from the pinned MIT upstream. This app deliberately uses
// only the image detector: it is an assignment demo, not an on-robot control
// binary. Target continuity, flash detection, effects and video output are the
// qidian-specific additions.
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "autoaim/config.hpp"
#include "autoaim/detector.hpp"
#include "autoaim/qidian_hit_effect.hpp"

namespace fs = std::filesystem;
using namespace autoaim;

namespace {

constexpr double kArmorCenterMinYRatio = 0.10;
constexpr double kArmorCenterMaxYRatio = 0.40;
constexpr float kTrackMaxDistancePx = 60.f;
constexpr float kTrackMaxVerticalJumpPx = 60.f;

struct Options {
    std::string input;
    std::string output = "video/output/target_effect.avi";
    std::string snapshot = "video/output/preview.png";
    std::string config = std::string(AUTOAIM_ROOT) + "/config/default.yaml";
    std::string enemy_color = "blue";
    bool use_classifier = false;
    bool preview = false;
    int max_frames = -1;
    int snapshot_frame = 10;
    int lost_grace_frames = 20;
    double min_plate_ratio = 0.80;
    double flash_mean_delta = 12.0;
    double flash_white_ratio = -1.0;
};

void usage() {
    std::cerr << "usage: qidian_effect_demo <video> [--out output.avi] [--config cfg.yaml]\n"
                 "       [--snapshot preview.png] [--snapshot-frame N] [--color red|blue]\n"
                 "       [--min-plate-ratio R] [--flash-delta D] [--flash-white R]\n"
                 "       [--classifier] [--preview] [--max-frames N]\n";
}

Options parseArgs(int argc, char** argv) {
    if (argc < 2) {
        usage();
        throw std::runtime_error("missing input video");
    }
    Options o;
    o.input = argv[1];
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        auto value = [&](const char* name) {
            if (i + 1 >= argc) throw std::runtime_error(std::string("missing value for ") + name);
            return std::string(argv[++i]);
        };
        if (arg == "--out") o.output = value("--out");
        else if (arg == "--snapshot") o.snapshot = value("--snapshot");
        else if (arg == "--snapshot-frame") o.snapshot_frame = std::stoi(value("--snapshot-frame"));
        else if (arg == "--min-plate-ratio") o.min_plate_ratio = std::stod(value("--min-plate-ratio"));
        else if (arg == "--flash-delta") o.flash_mean_delta = std::stod(value("--flash-delta"));
        else if (arg == "--flash-white") o.flash_white_ratio = std::stod(value("--flash-white"));
        else if (arg == "--classifier") o.use_classifier = true;
        else if (arg == "--config") o.config = value("--config");
        else if (arg == "--color") o.enemy_color = value("--color");
        else if (arg == "--max-frames") o.max_frames = std::stoi(value("--max-frames"));
        else if (arg == "--preview") o.preview = true;
        else throw std::runtime_error("unknown argument: " + arg);
    }
    return o;
}

cv::Rect detectionRect(const ArmorDetection& det) {
    std::vector<cv::Point> points;
    points.reserve(4);
    for (const auto& p : det.corners) points.emplace_back(cvRound(p.x), cvRound(p.y));
    return cv::boundingRect(points);
}

float area(const cv::Rect& r) { return static_cast<float>(r.width * r.height); }

cv::Rect clipRect(const cv::Rect& r, const cv::Size& size) {
    return r & cv::Rect(0, 0, size.width, size.height);
}

bool isPlausibleArmor(const ArmorDetection& detection, const cv::Size& frame_size) {
    const double y_ratio = detection.center.y / static_cast<double>(frame_size.height);
    return y_ratio >= kArmorCenterMinYRatio && y_ratio <= kArmorCenterMaxYRatio;
}

const ArmorDetection* selectTarget(const std::vector<ArmorDetection>& detections,
                                   const cv::Size& frame_size, bool has_track,
                                   const cv::Point2f& tracked_center) {
    const ArmorDetection* best = nullptr;
    if (has_track) {
        float best_distance = kTrackMaxDistancePx;
        for (const auto& detection : detections) {
            if (!isPlausibleArmor(detection, frame_size)) continue;
            if (std::abs(detection.center.y - tracked_center.y) > kTrackMaxVerticalJumpPx) continue;
            const float distance = static_cast<float>(cv::norm(detection.center - tracked_center));
            if (distance < best_distance) {
                best_distance = distance;
                best = &detection;
            }
        }
        return best;
    }

    float highest_ratio = 1.f;
    float largest_area = -1.f;
    for (const auto& detection : detections) {
        if (!isPlausibleArmor(detection, frame_size)) continue;
        const float y_ratio = detection.center.y / static_cast<float>(frame_size.height);
        const float detection_area = area(detectionRect(detection));
        if (y_ratio < highest_ratio ||
            (std::abs(y_ratio - highest_ratio) < 0.01f && detection_area > largest_area)) {
            highest_ratio = y_ratio;
            largest_area = detection_area;
            best = &detection;
        }
    }
    return best;
}

void drawTargetFrame(cv::Mat& frame, const cv::Rect& box, bool has_current, bool temp_lost,
                     int hp) {
    const cv::Rect safe = clipRect(box, frame.size());
    if (safe.width <= 0 || safe.height <= 0) return;
    const cv::Scalar color = temp_lost ? cv::Scalar(0, 180, 255) : cv::Scalar(0, 255, 0);
    cv::rectangle(frame, safe, color, has_current ? 2 : 1, cv::LINE_AA);
    cv::drawMarker(frame, safe.tl() + cv::Point(safe.width / 2, safe.height / 2),
                   cv::Scalar(255, 255, 0), cv::MARKER_CROSS, 12, 2, cv::LINE_AA);

    const int blocks = 10;
    const int filled = std::clamp((hp + 9) / 10, 0, blocks);
    const int bw = std::max(5, safe.width / blocks);
    const int x0 = safe.x + safe.width / 2 - bw * blocks / 2;
    const int y0 = safe.y - 13;
    for (int i = 0; i < blocks; ++i) {
        const cv::Rect block_rect(x0 + i * bw, y0, bw - 1, 6);
        cv::rectangle(frame, block_rect, {10, 10, 10}, cv::FILLED);
        const cv::Rect inner(block_rect.x + 1, block_rect.y + 1, block_rect.width - 2, 4);
        cv::rectangle(frame, inner, i < filled ? cv::Scalar(0, 50, 255) : cv::Scalar(50, 50, 50),
                      cv::FILLED);
    }
}

double roiMean(const cv::Mat& gray, const cv::Rect& roi, double& white_ratio) {
    if (roi.empty()) {
        white_ratio = 0.0;
        return 0.0;
    }
    const cv::Scalar mean = cv::mean(gray(roi));
    const cv::Mat white = gray(roi) > 235;
    white_ratio = static_cast<double>(cv::countNonZero(white)) / (roi.width * roi.height);
    return mean[0];
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const Options opts = parseArgs(argc, argv);
        Config cfg = Config::load(opts.config);
        cfg.detector.enemy_color =
            opts.enemy_color == "blue" ? Color::BLUE : Color::RED;
        cfg.detector.min_plate_ratio = static_cast<float>(opts.min_plate_ratio);
        // Pairing is anchored to real armor geometry: the two lamps of one
        // plate must be nearly level, close enough, and not span the whole
        // robot.  Individual over-exposed lamps are recovered separately in
        // Detector::findLightsIn().
        cfg.detector.max_center_y_diff = 0.45f;
        cfg.detector.max_pair_angle_diff_deg = 20.f;
        cfg.detector.max_gap_ratio = 2.8f;
        cfg.detector.max_plate_ratio = 4.2f;
        if (opts.use_classifier) {
            if (cfg.detector.model_path.empty())
                cfg.detector.model_path = std::string(AUTOAIM_ROOT) + "/model/mlp.onnx";
            if (cfg.detector.label_path.empty())
                cfg.detector.label_path = std::string(AUTOAIM_ROOT) + "/model/label.txt";
        } else {
            cfg.detector.model_path.clear();
            cfg.detector.label_path.clear();
        }

        cv::VideoCapture cap(opts.input);
        if (!cap.isOpened()) throw std::runtime_error("cannot open video: " + opts.input);
        const int width = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_WIDTH));
        const int height = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_HEIGHT));
        const double fps_raw = cap.get(cv::CAP_PROP_FPS);
        const double fps = std::isfinite(fps_raw) && fps_raw > 1.0 ? fps_raw : 25.0;
        const int total_frames = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_COUNT));
        std::printf("input: %dx%d, %.3f fps, %d frames\n", width, height, fps, total_frames);

        fs::path output_path(opts.output);
        if (output_path.has_parent_path()) fs::create_directories(output_path.parent_path());
        cv::VideoWriter writer(output_path.string(), cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), fps,
                               {width, height});
        if (!writer.isOpened())
            throw std::runtime_error("cannot open output video: " + output_path.string());

        Detector detector(cfg.detector);
        QidianHitEffect effect;
        cv::Mat frame;
        cv::Mat output;
        cv::Rect tracked_box;
        cv::Point2f tracked_center;
        bool has_track = false;
        int current_hits = 0;
        int lost_frames = 0;
        int tracked_frames = 0;
        int temp_lost_frames = 0;
        int max_lost_streak = 0;
        int hp = 100;
        int frame_index = 0;
        double baseline_mean = -1.0;
        double current_flash_delta = -1e9;
        double current_flash_white_ratio = 0.0;
        double max_flash_delta = -1e9;
        double max_flash_white_ratio = 0.0;
        int max_flash_frame = -1;
        cv::Mat best_flash_frame;
        bool wrote_snapshot = false;

        while (cap.read(frame)) {
            const double now_s = frame_index / fps;
            current_flash_delta = -1e9;
            current_flash_white_ratio = 0.0;
            DetectorDebug detector_debug;
            auto detections = detector.detect(frame, &detector_debug);

            const ArmorDetection* chosen =
                selectTarget(detections, frame.size(), has_track, tracked_center);

            if (chosen) {
                tracked_box = detectionRect(*chosen);
                tracked_center = chosen->center;
                has_track = true;
                lost_frames = 0;
                ++tracked_frames;
                cv::Mat gray;
                cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
                const cv::Rect roi = clipRect(tracked_box, frame.size());
                double white_ratio = 0.0;
                const double mean = roiMean(gray, roi, white_ratio);
                if (baseline_mean < 0.0) baseline_mean = mean;
                current_flash_delta = mean - baseline_mean;
                current_flash_white_ratio = white_ratio;
                const bool flash = frame_index > 6 &&
                    mean > baseline_mean + opts.flash_mean_delta &&
                    (opts.flash_white_ratio <= 0.0 || white_ratio > opts.flash_white_ratio);
                if (flash && effect.trigger(tracked_center, now_s)) {
                    current_hits++;
                    hp = std::max(0, hp - 25);
                    if (hp == 0) hp = 100;
                }
                baseline_mean = baseline_mean * 0.90 + mean * 0.10;
            } else if (has_track) {
                ++lost_frames;
                ++temp_lost_frames;
                max_lost_streak = std::max(max_lost_streak, lost_frames);
                if (lost_frames > opts.lost_grace_frames) has_track = false;
            }

            effect.update(now_s);
            if (has_track) drawTargetFrame(frame, tracked_box, chosen != nullptr, lost_frames > 0, hp);
            effect.draw(frame, now_s);

            char status[128];
            std::snprintf(status, sizeof(status), "QIDIAN ARMOR  hits:%d  %s", current_hits,
                          !has_track ? "NO TARGET" : (lost_frames > 0 ? "TEMP LOST" : "TRACK"));
            cv::putText(frame, status, {12, 28}, cv::FONT_HERSHEY_DUPLEX, 0.72, {0, 0, 0}, 5,
                        cv::LINE_AA);
            cv::putText(frame, status, {12, 28}, cv::FONT_HERSHEY_DUPLEX, 0.72,
                        {80, 255, 255}, 2, cv::LINE_AA);

            const cv::Point shake = effect.shakeOffset(now_s);
            if (shake.x != 0 || shake.y != 0) {
                const cv::Mat transform = (cv::Mat_<double>(2, 3) << 1, 0, shake.x, 0, 1, shake.y);
                cv::warpAffine(frame, output, transform, frame.size(), cv::INTER_NEAREST,
                               cv::BORDER_REPLICATE);
            } else {
                output = frame;
            }
            writer.write(output);
            if (current_flash_delta > max_flash_delta) {
                max_flash_delta = current_flash_delta;
                max_flash_white_ratio = current_flash_white_ratio;
                max_flash_frame = frame_index;
                best_flash_frame = output.clone();
            }
            if (!wrote_snapshot && frame_index >= opts.snapshot_frame) {
                const fs::path snapshot_path(opts.snapshot);
                if (snapshot_path.has_parent_path())
                    fs::create_directories(snapshot_path.parent_path());
                wrote_snapshot = cv::imwrite(snapshot_path.string(), output);
                if (wrote_snapshot) {
                    std::printf("\nsnapshot: %s\n", snapshot_path.string().c_str());
                    std::printf("debug: lights=%zu, pairs=%d, armors=%zu\n",
                                detector_debug.lights.size(),
                                detector_debug.pairs_before_classify,
                                detections.size());
                    for (const auto& light : detector_debug.lights) {
                        std::printf(
                            "light: center=(%.1f,%.1f), length=%.1f, width=%.1f, tilt=%.1f\n",
                            light.center.x, light.center.y, light.length, light.width,
                            light.tilt_deg);
                    }
                    if (!detector_debug.mask.empty()) {
                        fs::path mask_path = snapshot_path;
                        mask_path.replace_filename(snapshot_path.stem().string() + "_mask.png");
                        if (cv::imwrite(mask_path.string(), detector_debug.mask))
                            std::printf("mask: %s\n", mask_path.string().c_str());
                    }
                }
            }
            if (opts.preview) {
                cv::imshow("Qidian armor effect", output);
                if (cv::waitKey(1) == 27) break;
            }
            ++frame_index;
            if (frame_index % 50 == 0)
                std::printf("processed %d frames, hits %d\r", frame_index, current_hits);
            if (opts.max_frames > 0 && frame_index >= opts.max_frames) break;
        }

        writer.release();
        cap.release();
        if (!wrote_snapshot && !output.empty()) {
            const fs::path snapshot_path(opts.snapshot);
            if (snapshot_path.has_parent_path())
                fs::create_directories(snapshot_path.parent_path());
            wrote_snapshot = cv::imwrite(snapshot_path.string(), output);
            if (wrote_snapshot)
                std::printf("\nsnapshot: %s\n", snapshot_path.string().c_str());
        }
        if (!best_flash_frame.empty()) {
            fs::path best_flash_path(opts.snapshot);
            best_flash_path.replace_filename(opts.snapshot.empty()
                                                  ? "best_flash.png"
                                                  : fs::path(opts.snapshot).stem().string() +
                                                        "_best_flash.png");
            if (best_flash_path.has_parent_path())
                fs::create_directories(best_flash_path.parent_path());
            cv::imwrite(best_flash_path.string(), best_flash_frame);
            std::printf("flash debug: frame=%d, delta=%.2f, white=%.3f, image=%s\n",
                        max_flash_frame, max_flash_delta, max_flash_white_ratio,
                        best_flash_path.string().c_str());
        }
        if (opts.preview) cv::destroyAllWindows();
        std::printf(
            "\noutput: %s\nprocessed: %d frames, tracked: %d, temp lost: %d, "
            "max lost streak: %d, triggered hits: %d\n",
            output_path.string().c_str(), frame_index, tracked_frames, temp_lost_frames,
            max_lost_streak, current_hits);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
