#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <vector>

#include "thread_safe_queue.hpp"
#include "sensor_sync.hpp"

// 配置文件路径
const std::string CONFIG_FILE = "../config/sensor_sync.conf";

// 配置结构
struct Config {
    size_t queue_capacity = 8;
    long long max_delta_us = 300;
    std::string camera_file = "../data/camera.txt";
    std::string imu_file = "../data/imu.txt";
    std::string output_file = "../data/result.txt";
};

// 读取配置文件
Config read_config(const std::string& config_file) {
    Config config;
    std::ifstream file(config_file);
    if (!file.is_open()) {
        std::cerr << "Warning: cannot open config file " << config_file 
                  << ", using defaults" << std::endl;
        return config;
    }
    
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string key, value;
        if (!(iss >> key >> value)) continue;
        
        if (key == "queue_capacity") {
            config.queue_capacity = std::stoul(value);
        } else if (key == "max_delta_us") {
            config.max_delta_us = std::stoll(value);
        } else if (key == "camera_file") {
            config.camera_file = value;
        } else if (key == "imu_file") {
            config.imu_file = value;
        } else if (key == "output_file") {
            config.output_file = value;
        }
    }
    return config;
}

// 读取传感器数据文件
std::vector<SensorData> read_sensor_file(const std::string& filename, SensorType type) {
    std::vector<SensorData> data;
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Warning: cannot open " << filename << std::endl;
        return data;
    }
    
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) continue;
        std::istringstream iss(line);
        uint32_t seq;
        long long ts;
        if (!(iss >> seq >> ts)) continue;
        data.push_back({type, seq, ts});
    }
    return data;
}

// 生产者函数
void producer(const std::string& filename, SensorType type,
              ThreadSafeQueue<SensorData>& queue,
              std::atomic<int>& producers_left) {
    std::vector<SensorData> data = read_sensor_file(filename, type);
    
    for (const auto& item : data) {
        if (!queue.push(item)) {
            // 队列已关闭，停止生产
            break;
        }
    }
    
    // 当前生产者结束
    if (--producers_left == 0) {
        queue.close();
    }
}

// 消费者函数
void consumer(ThreadSafeQueue<SensorData>& queue,
              std::vector<SensorData>& cameras,
              std::vector<SensorData>& imus) {
    SensorData data;
    while (queue.pop(data)) {
        if (data.type == SensorType::CAMERA) {
            cameras.push_back(data);
        } else {
            imus.push_back(data);
        }
    }
}

// 输出匹配结果
void output_results(const std::vector<SyncResult>& results,
                    const std::string& output_file) {
    std::ofstream out(output_file);
    if (!out.is_open()) {
        std::cerr << "Error: cannot write to " << output_file << std::endl;
        return;
    }
    
    for (const auto& result : results) {
        out << "CAMERA " << result.camera.sequence;
        if (result.imu.has_value()) {
            out << " IMU " << result.imu->sequence
                << " DELTA " << result.delta_us;
        } else {
            out << " UNMATCHED";
        }
        out << "\n";
    }
    
    out.close();
    std::cout << "Results written to " << output_file << std::endl;
}

int main(int argc, char* argv[]) {
    // 读取配置
    Config config;
    if (argc > 1) {
        config = read_config(argv[1]);
    } else {
        config = read_config(CONFIG_FILE);
    }
    
    // 创建队列
    ThreadSafeQueue<SensorData> queue(config.queue_capacity);
    
    // 原子计数器
    std::atomic<int> producers_left(2);
    
    // 存储相机和IMU数据
    std::vector<SensorData> cameras, imus;
    
    // 启动生产者线程
    std::thread camera_producer(producer, config.camera_file, SensorType::CAMERA,
                                std::ref(queue), std::ref(producers_left));
    std::thread imu_producer(producer, config.imu_file, SensorType::IMU,
                             std::ref(queue), std::ref(producers_left));
    
    // 启动消费者线程
    std::thread consumer_thread(consumer, std::ref(queue),
                                std::ref(cameras), std::ref(imus));
    
    // 等待所有线程结束
    camera_producer.join();
    imu_producer.join();
    consumer_thread.join();
    
    // 执行时间戳同步
    std::vector<SyncResult> results = synchronize(cameras, imus, config.max_delta_us);
    
    // 输出结果
    output_results(results, config.output_file);
    
    return 0;
}
