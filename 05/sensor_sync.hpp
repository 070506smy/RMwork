#pragma once

#include <vector>
#include <optional>
#include <algorithm>
#include <cmath>
#include <climits>

enum class SensorType { CAMERA, IMU };

struct SensorData {
    SensorType type;
    std::uint32_t sequence;
    long long timestamp_us;
};

struct SyncResult {
    SensorData camera;
    std::optional<SensorData> imu;
    long long delta_us = 0;
};

inline std::vector<SyncResult> synchronize(
    std::vector<SensorData> cameras,
    std::vector<SensorData> imus,
    long long max_delta_us) {
    
    std::vector<SyncResult> results;
    
    // 按序列号排序相机数据
    std::sort(cameras.begin(), cameras.end(),
              [](const SensorData& a, const SensorData& b) {
                  return a.sequence < b.sequence;
              });
    
    // 按时间戳排序IMU数据
    std::sort(imus.begin(), imus.end(),
              [](const SensorData& a, const SensorData& b) {
                  return a.timestamp_us < b.timestamp_us;
              });
    
    // 对每个相机查找最接近的IMU
    for (const auto& cam : cameras) {
        SyncResult result;
        result.camera = cam;
        result.imu = std::nullopt;
        result.delta_us = 0;
        
        if (imus.empty()) {
            results.push_back(result);
            continue;
        }
        
        // 二分查找第一个时间戳 >= cam.timestamp_us 的IMU
        auto it = std::lower_bound(imus.begin(), imus.end(), cam.timestamp_us,
                                   [](const SensorData& imu, long long ts) {
                                       return imu.timestamp_us < ts;
                                   });
        
        long long best_delta = LLONG_MAX;
        std::optional<SensorData> best_imu = std::nullopt;
        
        // 检查当前元素
        if (it != imus.end()) {
            long long delta = std::llabs(cam.timestamp_us - it->timestamp_us);
            if (delta <= max_delta_us) {
                best_delta = delta;
                best_imu = *it;
            }
        }
        
        // 检查前一个元素
        if (it != imus.begin()) {
            auto prev = it - 1;
            long long delta = std::llabs(cam.timestamp_us - prev->timestamp_us);
            if (delta <= max_delta_us) {
                if (delta < best_delta) {
                    best_delta = delta;
                    best_imu = *prev;
                } else if (delta == best_delta && best_imu.has_value()) {
                    // 时间差相同，选择序列号较小的
                    if (prev->sequence < best_imu->sequence) {
                        best_imu = *prev;
                    }
                }
            }
        }
        
        if (best_imu.has_value()) {
            result.imu = best_imu;
            result.delta_us = best_delta;
        }
        
        results.push_back(result);
    }
    
    return results;
}
