#pragma once

#include <fstream>
#include <string>

// Optional context of one log line.
// srv_id: "host:port" of the server (printed as [host:port]).
// fields: connection logs, "conn=N fd=N STATE pid=N" (pid=- outside CGI).
//         Built by Connection::LogCtx(). Empty for logs without a connection.
struct LogContext {
	LogContext(const std::string& srv_id = "", const std::string& fields = "")
		: srv_id(srv_id), fields(fields) {}

	std::string	srv_id;
	std::string	fields;
};

enum class LogLevel {
	DEBUG,
	INFO,
	WARN,
	ERROR
};

// Static local variable – Meyers Singleton
class Logger {
	public:
		static Logger& GetInstance();

		Logger(const Logger&) 				= delete;
		Logger& operator=(const Logger&)	= delete;

		void Log(LogLevel level, const char* file, int line, const std::string& msg, const LogContext& ctx = {});
		static void PrintMsg(const std::string& msg);
		// Adds spaces on the right up to width. Longer text stays as is.
		static std::string	FillWithSpaces(const std::string& text, size_t width);

	private:
		Logger();
		~Logger() = default;
		void InitLogFile();

		std::ofstream	file_;
		bool			use_file_ = false;

};

#define LOG_INFO(...) Logger::GetInstance().Log(LogLevel::INFO, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_WARN(...) Logger::GetInstance().Log(LogLevel::WARN, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_ERROR(...) Logger::GetInstance().Log(LogLevel::ERROR, __FILE__, __LINE__, __VA_ARGS__)

#ifdef DEBUG_MODE
	#define LOG_DEBUG(...) Logger::GetInstance().Log(LogLevel::DEBUG, __FILE__, __LINE__, __VA_ARGS__)
#else
	#define LOG_DEBUG(...) (void(0))
#endif
