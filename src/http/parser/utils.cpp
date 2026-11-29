#include "http/parser/utils.hpp"

namespace{
	bool IsOWS(char c)
	{
		return (c == ' ' || c == '\t');
	}
}

std::string http::ToLower(std::string s)
{
	for (size_t i = 0; i < s.size(); i++)
	{
		unsigned char c = static_cast<unsigned char>(s[i]);
		if (c >= 'A' && c <= 'Z')
			s[i] = static_cast<char>(c - 'A' + 'a');
	}
	return s;
}
std::string http::TrimOWS(const std::string& s)
{
	size_t start = 0;
	while (start < s.size() && IsOWS(s[start]))
		start++;
	size_t end = s.size();
	while (end > start && IsOWS(s[end - 1]))
		end--;
	return s.substr(start, end - start);
}
