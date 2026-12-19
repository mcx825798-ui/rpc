#include <cstdio>
#include <iostream>
#include <signal.h>
#include <unistd.h>
#include <cstdlib>
#include <fcntl.h>
#include "rpc_server_config.h"
#include "log_manager.h"
#include "create_socket.h"
#include "message_cycle.h"
#include "rpc_service.h"
#include "service_manager.h"
#include "zk_conn_handler.h"
#include "thread_pool_singleton.h"

static std::atomic<bool> g_shutdown_requested{false};
static rpc::MessageCycle* g_message_cycle = nullptr;
static std::shared_ptr<rpc::CreateSocket> g_socket_server = nullptr;

void SignalHandler(int sig)
{
    LOG_INFO("Received signal: {}, initiating graceful shutdown", sig);
    
    g_shutdown_requested = true;
    
    if (g_message_cycle) {
        g_message_cycle->Stop();
    } else {
        LOG_WARN("Message cycle not available");
    }
}

void GracefulShutdown()
{
    LOG_INFO("Starting graceful shutdown...");
    
    if (g_socket_server) {
        LOG_INFO("Closing server socket...");
        g_socket_server.reset();
    }
    
    LOG_INFO("Closing all connections...");
    auto& connection_manager = rpc::ConnectionManager::GetInstance();
    connection_manager.CloseAll();
    
    LOG_INFO("Shutting down ThreadPool...");
    if (meeting_ctrl::ThreadPoolSingleton::exists()) {
        if (meeting_ctrl::ThreadPoolSingleton::shutdown(std::chrono::seconds(10))) {
            LOG_INFO("ThreadPool shut down successfully");
        } else {
            LOG_WARN("ThreadPool shutdown timeout, forcing stop");
            meeting_ctrl::ThreadPoolSingleton::destroy();
        }
    }
    
    LOG_INFO("Cleaning up ZooKeeper connections...");
    try {
        auto& zk_handler = rpc::ZkConnHandler::GetInstance();
        zk_handler.cleanup();
        // LOG_INFO("ZooKeeper cleanup completed");
    } catch (const std::exception& e) {
        LOG_ERROR("Exception during ZooKeeper cleanup: {}", e.what());
    } catch (...) {
        LOG_ERROR("Unknown exception during ZooKeeper cleanup");
    }
    
    LOG_INFO("Graceful shutdown completed");
}

int main(int argc, char *argv[])
{
    signal(SIGINT, SignalHandler);
    signal(SIGTERM, SignalHandler);
    
    std::atexit([]() {
        if (!g_shutdown_requested.load()) {
            LOG_WARN("Unexpected exit, performing cleanup...");
            GracefulShutdown();
        }
    });

    try {
        if (!Logger::GetInstance().Init())
        {
            std::cerr << "Failed to initialize logger" << std::endl;
            return -1;
        }

        std::string config_filename = "../config/rpc_server.json";
        auto &rpc_server_config = rpc::RpcServerConfig::GetInstance();
        if (!rpc_server_config.InitRpcServerConfig(config_filename))
        {
            LOG_ERROR("load config failed: {}", config_filename);
            return 1;
        }

        auto thread_pool_config = rpc_server_config.GetThreadPoolConfig();

        LOG_INFO("Initializing ThreadPool...");
        meeting_ctrl::ThreadPoolStruct config;
        config.core_threads = thread_pool_config->GetCoreThreads();
        config.max_threads = thread_pool_config->GetMaxThreads();
        config.max_queue_size = thread_pool_config->GetQueueSize();
        config.keep_alive_time = std::chrono::seconds(thread_pool_config->GetKeepAliveTime());

        if (!meeting_ctrl::ThreadPoolSingleton::init(config)) { 
            LOG_WARN("ThreadPool already initialized or failed to initialize");
        } else {
            LOG_INFO("ThreadPool initialized successfully with {} threads", config.max_threads);
        }

        std::string servers_ip = rpc_server_config.GetServersIp();
        int servers_port = rpc_server_config.GetServersPort();
        int servers_max_connections = rpc_server_config.GetMaxConnections();
        int socket_timeout_ms = rpc_server_config.GetTimeout();
        std::string servers_name_prefix = rpc_server_config.GetServersNamePrefix();

        g_socket_server = rpc::CreateSocket::Create(servers_name_prefix, servers_port, servers_max_connections, socket_timeout_ms, servers_ip);
        if (!g_socket_server)
        {
            LOG_ERROR("create socket server failed");
            return 1;
        }

        auto &connection_manager = rpc::ConnectionManager::GetInstance();
        auto message_cycle = std::make_unique<rpc::MessageCycle>(&connection_manager);

        if (!message_cycle)
        {
            LOG_ERROR("init message cycle failed");
            return 1;
        }

        if (!message_cycle->AddListenFd(g_socket_server->GetFd()))
        {
            LOG_ERROR("add server socket to message cycle failed");
            return 1;
        }

        auto rpc_service = std::make_shared<rpc::RpcService>();
        if (!rpc::ServiceManager::GetInstance().RegisterService(rpc_service))
        {
            LOG_ERROR("Failed to register rpc service");
            return 1;
        }

        auto& zk_handler = rpc::ZkConnHandler::GetInstance();
        auto registry_config = rpc_server_config.GetServiceRegistryConfig();
        if (!zk_handler.registerServicesFromConfig(registry_config))
        {
            LOG_ERROR("Failed to register services to ZooKeeper");
            return 1;
        }

        g_message_cycle = message_cycle.get();
        LOG_INFO("Server starting, listening on {}:{}", servers_ip, servers_port);
        
        message_cycle->Loop();

        LOG_INFO("Message loop ended, starting shutdown process");
        
    } catch (const std::exception& e) {
        LOG_ERROR("Exception in main: {}", e.what());
        GracefulShutdown();
        return 1;
    } catch (...) {
        LOG_ERROR("Unknown exception in main");
        GracefulShutdown();
        return 1;
    }
    
    g_shutdown_requested = true;
    GracefulShutdown();
    
    return 0;
}