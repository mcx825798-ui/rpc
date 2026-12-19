#pragma once
#include <string>
#include <memory>
#include <mutex>
#include <atomic>
#include <functional>
#include <future>
#include <sys/socket.h>
#include <netinet/in.h>
#include "message.pb.h"
#include "message.pb.h"
#include "connection.h"
#include "rpc_protocol.h"
#include "zstd_compress.h"
#include "aes_encrypt.h"
#include "serializer_manager.h"
#include "log_manager.h"
#include "error_code.h"
#include "rpc_protocol.h"
namespace rpc
{

    class RpcClient
    {
    public:
        using ResponseCallback = std::function<void(const std::string &, bool)>;

        explicit RpcClient(const std::string &config_path = "../config/rpc_client.json");
        ~RpcClient();

        RpcClient(const RpcClient &) = delete;
        RpcClient &operator=(const RpcClient &) = delete;

        bool loadConfig(const std::string &conf_path);

        bool Connect();

        std::string GetServerAddress(const std::string &zk_namespace) const;

        bool initSocket(int &fd);
        bool validateServerInfo(const std::string &ip, int port, int fd);
        bool tryConnect(int fd, const struct sockaddr_in &server_addr, int retry_count);
        bool waitForConnection(int fd, int retry_count);

        void Disconnect();

        template <typename Response, typename Request>
        bool Call(const std::string &service_name,
                  const std::string &method_name,
                  const Request &request,
                  SerializeType serialize_type,
                  Response &response)
        {
            try
            {
                std::lock_guard<std::mutex> lock(mutex_);

                if (!checkConnection())
                {
                    LOG_ERROR("Connection check failed");
                    return false;
                }
                std::string encrypted_data;
                if (!prepareAndSerializeRequest(service_name, method_name, request,
                                                serialize_type, encrypted_data))
                {
                    return false;
                }
                if (!sendAndReceiveResponse(encrypted_data))
                {
                    return false;
                }
                // CLIENT_INFO("sendAndReceiveResponse success, fd: {}", socket_fd_);

                return processResponse(response, serialize_type);
            }
            catch (const std::exception &e)
            {
                LOG_ERROR("RPC call exception: {}", e.what());
                return false;
            }
        }

        template <typename Response, typename Request>
        std::future<Response> AsyncCall(
            const std::string &service_name,
            const std::string &method_name,
            const Request &request,
            SerializeType serialize_type)
        {

            return std::async(std::launch::async,
                              [this, service_name, method_name, request, serialize_type]()
                              {
                                  Response response;
                                  if (this->Call<Response, Request>(
                                          service_name, method_name, request, serialize_type, response))
                                  {
                                      return response;
                                  }
                                  throw std::runtime_error("RPC call failed");
                              });
        }

        bool IsConnected() const { return is_connected_; }

    private:
        bool Reconnect();

        uint64_t GenerateSequenceId();

        bool checkConnection();

        template <typename Request>
        bool prepareAndSerializeRequest(
            const std::string &service_name,
            const std::string &method_name,
            const Request &request,
            SerializeType serialize_type,
            std::string &encrypted_data)
        {
            std::string user_serialized_data = SerializerManager::serialize(request, serialize_type);
            if (user_serialized_data.empty())
            {
                LOG_ERROR("Failed to serialize request");
                return false;
            }
            // CLIENT_INFO("User data serialized, size: {}", user_serialized_data.size());
            
            RpcRequest rpc_request;
            rpc_request.setServiceName(service_name);
            rpc_request.setMethodName(method_name);
            rpc_request.setPayload(user_serialized_data);
            rpc_request.setSequenceId(GenerateSequenceId());

            std::string rpc_serialized_data;
            if (!rpc_request.Serialize(rpc_serialized_data))
            {
                LOG_ERROR("RpcRequest serialize failed");
                return false;
            }
            // CLIENT_INFO("RPC request serialized, size: {}", rpc_serialized_data.size());

            std::string compressed_data;
            if (!ZstdCompress::getInstance().CompressString(rpc_serialized_data, compressed_data))
            {
                LOG_ERROR("RpcRequest compress failed");
                return false;
            }
            // CLIENT_INFO("Data compressed, size: {} -> {}", rpc_serialized_data.size(), compressed_data.size());

            if (!AesEncrypt::getInstance().Encrypt(compressed_data, encrypted_data))
            {
                LOG_ERROR("RpcRequest encrypt failed");
                return false;
            }
            // CLIENT_INFO("Data encrypted, size: {} -> {}", compressed_data.size(), encrypted_data.size());

            return true;
        }

        bool sendAndReceiveResponse(const std::string &encrypted_data);

        template <typename Response>
        bool processResponse(Response &response, SerializeType serialize_type)
        {
            if (!connection_->ReadWithTimeout(timeout_ms_))
            {
                LOG_ERROR("Failed to read response data within timeout");
                return false;
            }

            std::string raw_response_data = connection_->GetReadBufferData();
            if (raw_response_data.empty())
            {
                LOG_ERROR("No response data received");
                return false;
            }

            // CLIENT_INFO("Received raw response data, size: {}", raw_response_data.size());

            std::string decrypted_data;
            if (!AesEncrypt::getInstance().Decrypt(raw_response_data, decrypted_data))
            {
                LOG_ERROR("Failed to decrypt response data");
                return false;
            }

            // CLIENT_INFO("Decrypted response data, size: {}", decrypted_data.size());

            std::string decompressed_data;
            if (!ZstdCompress::getInstance().DecompressString(decrypted_data, decompressed_data))
            {
                LOG_ERROR("Failed to decompress response data");
                return false;
            }

            // CLIENT_INFO("Decompressed response data, size: {}", decompressed_data.size());

            RpcResponse rpc_response;
            if (!rpc_response.Deserialize(decompressed_data))
            {
                LOG_ERROR("Failed to deserialize RPC response");
                return false;
            }

            if (rpc_response.getErrorCode() != static_cast<uint32_t>(ErrorCode::SUCCESS))
            {
                LOG_ERROR("RPC call failed: {} (code: {})",
                          rpc_response.getErrorMessage(),
                          rpc_response.getErrorCode());
                return false;
            }

            std::string result_data = rpc_response.getResultData();
            if (!SerializerManager::deserialize(result_data, response, serialize_type))
            {
                LOG_ERROR("Failed to deserialize user response data");
                return false;
            }

            CLIENT_INFO("Successfully processed response");
            return true;
        }

    private:
        int timeout_ms_;
        int retry_times_;
        std::string zk_namespace_;
        int socket_fd_{-1};

        std::shared_ptr<Connection> connection_;
        std::mutex mutex_;

        std::atomic<uint64_t> sequence_id_{0};
        std::atomic<bool> is_connected_{false};
    };

} // namespace rpc