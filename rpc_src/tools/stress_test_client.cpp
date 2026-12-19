#include "../core/rpc_client.h"
#include "../core/error_code.h"
#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <atomic>
#include <vector>
#include <future>
#include <iomanip>
#include <nlohmann/json.hpp>

using json = nlohmann::json;
using namespace rpc;

std::atomic<int> total_requests{0};
std::atomic<int> success_count{0};
std::atomic<int> error_count{0};
std::atomic<long long> total_response_time{0};

struct StressTestConfig {
    int num_requests = 100;
    int concurrent_clients = 10;
    int test_duration_seconds = 0;
    std::string server_config = "/usr/team_project/rpc/config/rpc_client.json";
    bool verbose = false;
};

void performSingleRequest(RpcClient& client, int request_id, bool verbose) {
    auto start = std::chrono::high_resolution_clock::now();
    
    try {
        json request;
        request["message"] = "stress test request " + std::to_string(request_id);
        request["timestamp"] = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        
        json response;
        bool success = client.Call<json, json>(
            "RpcService",
            "Echo",
            request,
            SerializeType::JSON,
            response
        );
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        total_requests.fetch_add(1);
        total_response_time.fetch_add(duration.count());
        
        if (success) {
            success_count.fetch_add(1);
            if (verbose) {
                std::cout << "[请求 " << request_id << "] 成功 - 耗时: " 
                         << duration.count() / 1000.0 << "ms" << std::endl;
            }
        } else {
            error_count.fetch_add(1);
            if (verbose) {
                std::cout << "[请求 " << request_id << "] 失败" << std::endl;
            }
        }
    } catch (const std::exception& e) {
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        total_requests.fetch_add(1);
        total_response_time.fetch_add(duration.count());
        error_count.fetch_add(1);
        
        if (verbose) {
            std::cout << "[请求 " << request_id << "] 异常: " << e.what() << std::endl;
        }
    }
}

void clientWorker(int worker_id, const StressTestConfig& config) {
    try {
        RpcClient client(config.server_config);
        
        if (config.test_duration_seconds > 0) {
            auto start_time = std::chrono::steady_clock::now();
            auto end_time = start_time + std::chrono::seconds(config.test_duration_seconds);
            
            int request_id = 0;
            while (std::chrono::steady_clock::now() < end_time) {
                performSingleRequest(client, worker_id * 100000 + request_id, config.verbose);
                request_id++;
                
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        } else {
            int requests_per_client = config.num_requests / config.concurrent_clients;
            if (worker_id == 0) {
                requests_per_client += config.num_requests % config.concurrent_clients;
            }
            
            for (int i = 0; i < requests_per_client; i++) {
                performSingleRequest(client, worker_id * 100000 + i, config.verbose);
                
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        
        if (config.verbose) {
            std::cout << "[客户端 " << worker_id << "] 完成" << std::endl;
        }
        
    } catch (const std::exception& e) {
        std::cerr << "[客户端 " << worker_id << "] 错误: " << e.what() << std::endl;
    }
}

void showHelp(const char* program_name) {
    std::cout << "RPC 压测客户端" << std::endl;
    std::cout << "使用方法: " << program_name << " [选项]" << std::endl;
    std::cout << std::endl;
    std::cout << "选项:" << std::endl;
    std::cout << "  -n, --requests NUM     总请求数 (默认: 100)" << std::endl;
    std::cout << "  -c, --clients NUM      并发客户端数 (默认: 10)" << std::endl;
    std::cout << "  -t, --time SECONDS     测试时长(秒), 0表示按请求数测试 (默认: 0)" << std::endl;
    std::cout << "  -f, --config FILE      客户端配置文件 (默认: ../config/rpc_client.json)" << std::endl;
    std::cout << "  -v, --verbose          显示详细日志" << std::endl;
    std::cout << "  -h, --help             显示帮助信息" << std::endl;
    std::cout << std::endl;
    std::cout << "示例:" << std::endl;
    std::cout << "  " << program_name << " -n 1000 -c 50" << std::endl;
    std::cout << "  " << program_name << " -t 60 -c 20 -v" << std::endl;
}

StressTestConfig parseArgs(int argc, char* argv[]) {
    StressTestConfig config;
    
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        
        if (arg == "-n" || arg == "--requests") {
            if (i + 1 < argc) {
                config.num_requests = std::stoi(argv[++i]);
            }
        } else if (arg == "-c" || arg == "--clients") {
            if (i + 1 < argc) {
                config.concurrent_clients = std::stoi(argv[++i]);
            }
        } else if (arg == "-t" || arg == "--time") {
            if (i + 1 < argc) {
                config.test_duration_seconds = std::stoi(argv[++i]);
            }
        } else if (arg == "-f" || arg == "--config") {
            if (i + 1 < argc) {
                config.server_config = argv[++i];
            }
        } else if (arg == "-v" || arg == "--verbose") {
            config.verbose = true;
        } else if (arg == "-h" || arg == "--help") {
            showHelp(argv[0]);
            exit(0);
        } else {
            std::cerr << "未知参数: " << arg << std::endl;
            showHelp(argv[0]);
            exit(1);
        }
    }
    
    return config;
}

int main(int argc, char* argv[]) {
    try {
        StressTestConfig config = parseArgs(argc, argv);
        
        if (config.num_requests <= 0 || config.concurrent_clients <= 0) {
            std::cerr << "错误: 请求数和并发数必须大于0" << std::endl;
            return 1;
        }
        
        if (config.concurrent_clients > config.num_requests && config.test_duration_seconds == 0) {
            std::cerr << "错误: 并发数不能大于总请求数（基于请求数测试时）" << std::endl;
            return 1;
        }
        
        std::cout << "========== 压测配置 ==========" << std::endl;
        if (config.test_duration_seconds > 0) {
            std::cout << "测试模式: 基于时间 (" << config.test_duration_seconds << "秒)" << std::endl;
        } else {
            std::cout << "测试模式: 基于请求数 (" << config.num_requests << "个请求)" << std::endl;
        }
        std::cout << "并发客户端: " << config.concurrent_clients << std::endl;
        std::cout << "服务器配置: " << config.server_config << std::endl;
        std::cout << "=============================" << std::endl;
        
        auto start_time = std::chrono::high_resolution_clock::now();
        
        std::vector<std::thread> workers;
        for (int i = 0; i < config.concurrent_clients; i++) {
            workers.emplace_back(clientWorker, i, std::ref(config));
        }
        
        for (auto& worker : workers) {
            worker.join();
        }
        
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
        
        int total_reqs = total_requests.load();
        int success = success_count.load();
        int errors = error_count.load();
        long long total_time_us = total_response_time.load();
        
        double test_duration_sec = duration.count() / 1000.0;
        double success_rate = total_reqs > 0 ? (double)success / total_reqs * 100.0 : 0.0;
        double qps = test_duration_sec > 0 ? success / test_duration_sec : 0.0;
        double avg_response_time = total_reqs > 0 ? (double)total_time_us / total_reqs / 1000.0 : 0.0;
        
        std::cout << std::endl;
        std::cout << "========== 压测结果 ==========" << std::endl;
        std::cout << "测试时长: " << test_duration_sec << " 秒" << std::endl;
        std::cout << "总请求数: " << total_reqs << std::endl;
        std::cout << "成功请求: " << success << std::endl;
        std::cout << "失败请求: " << errors << std::endl;
        std::cout << "成功率: " << std::fixed << std::setprecision(2) << success_rate << "%" << std::endl;
        std::cout << "QPS: " << std::fixed << std::setprecision(2) << qps << std::endl;
        std::cout << "平均响应时间: " << std::fixed << std::setprecision(2) << avg_response_time << " ms" << std::endl;
        std::cout << "=============================" << std::endl;
        
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "压测失败: " << e.what() << std::endl;
        return 1;
    }
} 