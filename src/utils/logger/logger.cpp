#include "utils/logger/logger.hpp"
#include "utils/logger/colors.hpp"

#include <iostream>
#include <ctime>
#include <cstdio>
#include <sys/stat.h>
#include <chrono>

namespace {

	// Column widths, so the same columns line up on every line
	constexpr size_t	kLocationWidth = 22;	// signal_handler.cpp:10
	constexpr size_t	kSrvWidth = 18;			// [127.0.0.1:8080]
	constexpr size_t	kFieldsWidth = 32;		// conn=1   fd=6   READ  pid=-

	// Adds spaces on the right up to width. Longer text stays as is.
	std::string	FillWithSpaces(const std::string& text, size_t width){
		if (text.size() >= width)
			return text;
		return text + std::string(width - text.size(), ' ');
	}

	std::string CurrentTime() {

		auto		time_point = std::chrono::system_clock::now();
 		std::time_t	seconds = std::chrono::system_clock::to_time_t(time_point);
		auto		ms = std::chrono::duration_cast<std::chrono::milliseconds>(time_point.time_since_epoch()).count() % 1000;

		auto local_tm = std::localtime(&seconds);
		if (!local_tm)
			return "??:??:??.???";

		char timestamp[16];
		std::snprintf(timestamp, sizeof(timestamp), "%02d:%02d:%02d.%03d",
					local_tm->tm_hour,
					local_tm->tm_min,
					local_tm->tm_sec,
					static_cast<int>(ms));

		return timestamp;
	}
}

Logger::Logger(){
	#ifdef LOG_TO_FILE
		InitLogFile();
	#endif
}

Logger&  Logger::GetInstance(){
	static Logger instance;
	return instance;
}

void Logger::InitLogFile(){
	mkdir("log", 0755);

	std::time_t		now = std::time(nullptr);
	std::tm*		tm = std::localtime(&now);
	if (!tm){
		std::cerr << "[Logger] localtime failed." << "\n";
		return;
	}

	char	timestamp[32];
	std::strftime(timestamp, sizeof(timestamp), "%m-%d_%H-%M", tm);
	
	std::string	path = std::string("log/") + timestamp + ".log";
	file_.open(path, std::ios::out);
	if (file_.is_open())
		use_file_ = true;
	else
		std::cerr << "[Logger] Cannot open log file: " << path << "\n";
}

// Prints one log line:
//         time      [LEVEL]      file:line               [srv_id]              fields               message
//   16:20:49.252 [--DEBUG--] connection.cpp:84      [127.0.0.1:8080]   conn=1 fd=6 READ pid=-   recv 96 bytes
//
// ctx is optional:
//   ctx.srv_id - "host:port" of the server
//   ctx.fields - connection fields "conn=N fd=N STATE pid=N"
// If both are empty (e.g. startup logs), their columns are skipped.
//
// Each *_col variable is one column, already filled with spaces
// to a fixed width, so columns line up on every line.
void Logger::Log(LogLevel level, const char *file, int line, const std::string &msg, const LogContext& ctx){
	const char *label = nullptr;
	const char* color = nullptr;

	switch (level){
		case LogLevel::DEBUG:	label = "[--DEBUG--]"; color=clrs::kCyan; break;
		case LogLevel::INFO:	label = "[--INFO---]"; color=clrs::kGreen; break;
		case LogLevel::WARN:	label = "[--WARN---]"; color=clrs::kYellow; break;
		case LogLevel::ERROR:	label = "[--ERROR--]"; color=clrs::kRed; break;
	}

	std::string	file_short = std::string(file);
	size_t		i = file_short.find_last_of('/');
	std::string	location = file_short.substr(i+1) + ":" + std::to_string(line);
	std::string	time = CurrentTime();

	// "parser.cpp:255" + spaces
	std::string location_col = FillWithSpaces(location, kLocationWidth);

	std::string	srv_col;		// "[127.0.0.1:8080]" + spaces, or empty
	std::string	fields_col;		// "conn=1 fd=6 READ pid=-" + spaces, or empty
	bool		has_ctx = !ctx.srv_id.empty() || !ctx.fields.empty();
	if (has_ctx){
		std::string srv;
		if (!ctx.srv_id.empty())
			srv = "[" + ctx.srv_id + "]";	// no empty "[]"
		srv_col = FillWithSpaces(srv, kSrvWidth) + " ";
		fields_col = FillWithSpaces(ctx.fields, kFieldsWidth) + " ";
	}

	std::cerr	<< time << ' '
				<< color << label << clrs::kReset << ' '
				<< clrs::kBold << location_col << clrs::kReset << ' '
				<< clrs::kDim << srv_col << clrs::kReset
				<< fields_col
				<< msg << '\n';

	#ifdef LOG_TO_FILE
		if (use_file_){
			file_	<< time << ' ' << label << ' '
					<< location_col << ' '
					<< srv_col
					<< fields_col
					<< msg << '\n';
			if (level == LogLevel::WARN || level == LogLevel::ERROR)
				file_ << std::flush;
		}
	#endif
}

void	Logger::PrintMsg(const std::string& msg){
	std::cout << msg << std::endl;
}
