#include <gtest/gtest.h>
#include "headers.h"

TEST(iterHeaders, Empty) {
  int count = 0;
  iterHeaders("", [&](std::string_view, std::string_view) { count++; });
  EXPECT_EQ(count, 0);
  
  iterHeaders("\r\n\r\n", [&](std::string_view, std::string_view) { count++; });
  EXPECT_EQ(count, 0);
}

TEST(iterHeaders, SkipRequestLine) {
  std::string request = 
      "GET / HTTP/1.1\r\n"
      "Host: example.com\r\n"
      "\r\n";
  
  bool found_host = false;
  iterHeaders(request, [&](std::string_view name, std::string_view value) {
    EXPECT_NE(name, "GET");
    if (name == "Host") {
      found_host = true;
      EXPECT_EQ(value, "example.com");
    }
  });
  EXPECT_TRUE(found_host);
}

TEST(iterHeaders, SingleHeader) {
  std::string headers = "Content-Type: application/json\r\n\r\n";
  
  int count = 0;
  iterHeaders(headers, [&](std::string_view name, std::string_view value) {
    count++;
    EXPECT_EQ(name, "Content-Type");
    EXPECT_EQ(value, "application/json");
  });
  EXPECT_EQ(count, 1);
}

TEST(iterHeaders, MultipleHeaders) {
  std::string headers = 
      "Host: example.com\r\n"
      "Content-Type: text/html\r\n"
      "Connection: keep-alive\r\n"
      "\r\n";
  
  std::vector<std::pair<std::string, std::string>> expected = {
      {"Host", "example.com"},
      {"Content-Type", "text/html"},
      {"Connection", "keep-alive"}
  };
  
  int i = 0;
  iterHeaders(headers, [&](std::string_view name, std::string_view value) {
    EXPECT_LT(i, expected.size());
    EXPECT_EQ(name, expected[i].first);
    EXPECT_EQ(value, expected[i].second);
    i++;
  });
  EXPECT_EQ(i, expected.size());
}

TEST(iterHeaders, MultipleSameHeaders) {
  std::string headers = 
      "Cookie: session=abc\r\n"
      "Cookie: user=123\r\n"
      "\r\n";
  
  std::vector<std::string> values;
  iterHeaders(headers, [&](std::string_view name, std::string_view value) {
    EXPECT_EQ(name, "Cookie");
    values.push_back(std::string(value));
  });
  
  EXPECT_EQ(values.size(), 2);
  EXPECT_EQ(values[0], "session=abc");
  EXPECT_EQ(values[1], "user=123");
}

TEST(findHostPort, Simple) {
  std::string request = 
      "GET / HTTP/1.1\r\n"
      "Host: example.com:8080\r\n"
      "\r\n";
  
  auto [host, port] = findHostPort(request);
  EXPECT_EQ(host, "example.com");
  EXPECT_EQ(port, "8080");
}

TEST(findHostPort, NoHost) {
  std::string request = 
      "GET / HTTP/1.1\r\n"
      "User-Agent: test\r\n"
      "\r\n";
  
  auto [host, port] = findHostPort(request);
  EXPECT_TRUE(host.empty());
  EXPECT_EQ(port, "80"); // default
}

TEST(findContentLength, Simple) {
  std::string response = 
      "HTTP/1.1 200 OK\r\n"
      "Content-Length: 1234\r\n"
      "\r\n";
  
  auto length = findContentLength(response);
  EXPECT_TRUE(length.has_value());
  EXPECT_EQ(*length, 1234);
}

TEST(findContentLength, NoContentLength) {
  std::string response = 
      "HTTP/1.1 200 OK\r\n"
      "Connection: close\r\n"
      "\r\n";
  
  auto length = findContentLength(response);
  EXPECT_FALSE(length.has_value());
}

TEST(HeadersTest, FindHostPort) {
    std::string request = 
        "GET / HTTP/1.1\r\n"
        "Host: example.com:8080\r\n"
        "User-Agent: test\r\n\r\n";
    
    auto [host, port] = findHostPort(request);
    EXPECT_EQ(host, "example.com");
    EXPECT_EQ(port, "8080");
}

TEST(HeadersTest, FindContentLength) {
    std::string response =
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 1234\r\n"
        "\r\n";
    
    auto length = findContentLength(response);
    EXPECT_TRUE(length.has_value());
    EXPECT_EQ(*length, 1234);
}

TEST(HeadersTest, IterHeaders) {
    std::string headers =
        "Host: example.com\r\n"
        "Content-Type: text/html\r\n"
        "\r\n";
    
    int count = 0;
    iterHeaders(headers, [&](std::string_view name, std::string_view value) {
        count++;
        if (name == "Host") {
            EXPECT_EQ(value, "example.com");
        }
    });
    EXPECT_EQ(count, 2);
}