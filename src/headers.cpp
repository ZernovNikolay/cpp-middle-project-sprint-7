#include "headers.h"

#include <ranges>
#include <string_view>

using namespace std::string_view_literals;

using Callback = std::function<void(std::string_view, std::string_view)>;


void iterHeaders(std::string_view req, Callback&& callback) {
  auto header_end = req.find("\r\n\r\n");
  if (header_end == std::string_view::npos) return;
  
  auto headers = req.substr(0, header_end);
  for (auto line : headers | std::views::split("\r\n"sv)) {
    auto line_sv = std::string_view(line);
    auto colon = line_sv.find(':');
    if (colon == std::string_view::npos) continue;
    
    auto name = line_sv.substr(0, colon);
    auto value = line_sv.substr(colon + 1);
    while (!value.empty() && value[0] == ' ') value.remove_prefix(1);
    
    callback(name, value);
  }
}

std::pair<std::string, std::string> findHostPort(std::string_view req) {
  std::string host, port = "80";
  iterHeaders(req, [&](std::string_view name, std::string_view value) {
    if (name == "Host"sv) {
      auto colon = value.find(':');
      if (colon != std::string_view::npos) {
        host = value.substr(0, colon);
        port = value.substr(colon + 1);
      } else {
        host = value;
      }
    }
  });
  return {host, port};
}

std::optional<size_t> findContentLength(std::string_view rsp) {
  std::optional<size_t> result;
  iterHeaders(rsp, [&](std::string_view name, std::string_view value) {
    if (name == "Content-Length"sv) {
      try {
        result = std::stoull(std::string(value));
      } catch (...) {}
    }
  });
  return result;
}
