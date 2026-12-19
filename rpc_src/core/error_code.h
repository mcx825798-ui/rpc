#pragma once

#include <string>
#include <unordered_map>

namespace rpc
{

    enum class ErrorCode : uint32_t
    {
        SUCCESS = 0,

        SYSTEM_ERROR = 1,
        UNKNOWN_ERROR = 2,
        OPERATION_TIMEOUT = 3,
        MEMORY_ALLOCATION_ERROR = 4,

        NETWORK_ERROR = 1000,
        CONNECTION_LOST = 1001,
        SOCKET_ERROR = 1002,
        BIND_FAILED = 1003,
        LISTEN_FAILED = 1004,
        CONNECT_FAILED = 1005,
        SEND_FAILED = 1006,
        RECEIVE_FAILED = 1007,

        SERIALIZE_ERROR = 2000,
        DESERIALIZE_ERROR = 2001,
        INVALID_MESSAGE_FORMAT = 2002,
        PROTOCOL_ERROR = 2003,

        SERVICE_NOT_FOUND = 3000,
        METHOD_NOT_FOUND = 3001,
        SERVICE_ALREADY_EXISTS = 3002,
        INVALID_SERVICE_NAME = 3003,
        SERVICE_UNAVAILABLE = 3004,

        INVALID_ARGUMENT = 4000,
        ARGUMENT_OUT_OF_RANGE = 4001,
        INVALID_CONFIG = 4002,

        BUSINESS_ERROR = 5000,

        INVALID_REQUEST = 6000,
        METHOD_ERROR = 6001,
        INTERNAL_ERROR = 6002,
    };

    class Error
    {
    public:
        static std::string getErrorMessage(ErrorCode code)
        {
            static const std::unordered_map<ErrorCode, std::string> error_messages = {
                {ErrorCode::SUCCESS, "Success"},
                {ErrorCode::SYSTEM_ERROR, "System error"},
                {ErrorCode::UNKNOWN_ERROR, "Unknown error"},
                {ErrorCode::OPERATION_TIMEOUT, "Operation timeout"},
                {ErrorCode::MEMORY_ALLOCATION_ERROR, "Memory allocation failed"},

                {ErrorCode::NETWORK_ERROR, "Network error"},
                {ErrorCode::CONNECTION_LOST, "Connection lost"},
                {ErrorCode::SOCKET_ERROR, "Socket error"},
                {ErrorCode::BIND_FAILED, "Bind failed"},
                {ErrorCode::LISTEN_FAILED, "Listen failed"},
                {ErrorCode::CONNECT_FAILED, "Connect failed"},
                {ErrorCode::SEND_FAILED, "Send failed"},
                {ErrorCode::RECEIVE_FAILED, "Receive failed"},

                {ErrorCode::SERIALIZE_ERROR, "Serialize error"},
                {ErrorCode::DESERIALIZE_ERROR, "Deserialize error"},
                {ErrorCode::INVALID_MESSAGE_FORMAT, "Invalid message format"},
                {ErrorCode::PROTOCOL_ERROR, "Protocol error"},

                {ErrorCode::SERVICE_NOT_FOUND, "Service not found"},
                {ErrorCode::METHOD_NOT_FOUND, "Method not found"},
                {ErrorCode::SERVICE_ALREADY_EXISTS, "Service already exists"},
                {ErrorCode::INVALID_SERVICE_NAME, "Invalid service name"},
                {ErrorCode::SERVICE_UNAVAILABLE, "Service unavailable"},

                {ErrorCode::INVALID_ARGUMENT, "Invalid argument"},
                {ErrorCode::ARGUMENT_OUT_OF_RANGE, "Argument out of range"},
                {ErrorCode::INVALID_CONFIG, "Invalid configuration"},

                {ErrorCode::BUSINESS_ERROR, "Business error"},
            };

            auto it = error_messages.find(code);
            return it != error_messages.end() ? it->second : "Unknown error code";
        }
    };

    class ErrorResult
    {
    public:
        ErrorResult() : code_(ErrorCode::SUCCESS) {}
        explicit ErrorResult(ErrorCode code) : code_(code) {}
        ErrorResult(ErrorCode code, const std::string &message)
            : code_(code), message_(message) {}

        bool isOk() const { return code_ == ErrorCode::SUCCESS; }
        ErrorCode code() const { return code_; }
        const std::string &message() const { return message_; }

        std::string toString() const
        {
            if (message_.empty())
            {
                return Error::getErrorMessage(code_);
            }
            return Error::getErrorMessage(code_) + ": " + message_;
        }

    private:
        ErrorCode code_;
        std::string message_;
    };

} // namespace rpc