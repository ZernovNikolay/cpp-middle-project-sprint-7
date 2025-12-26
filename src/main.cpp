#include "headers.h"

#include <boost/asio.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/use_awaitable.hpp>

#include <string_view>
#include <iostream>
#include <print>

using boost::asio::io_service;
using boost::asio::co_spawn;
using boost::asio::async_read_until;
using boost::asio::awaitable;
using boost::asio::use_awaitable;
using boost::system::error_code;
using boost::asio::buffer;
using boost::asio::dynamic_buffer;
using boost::asio::transfer_at_least;
using boost::asio::ip::tcp;


constexpr std::string_view delimiter = "\r\n\r\n";


awaitable<void> session(tcp::socket client_socket, io_service& io_service)
{
  try {
    std::string client_data;
    co_await async_read_until(client_socket, dynamic_buffer(client_data), delimiter, use_awaitable);
    
    auto [host, port] = findHostPort(client_data);
    if (host.empty()) {
      std::cerr << "No Host header" << std::endl;
      co_return;
    }
    
    tcp::resolver resolver(io_service);
    auto endpoints = co_await resolver.async_resolve(host, port, use_awaitable);
    
    tcp::socket server_socket(io_service);
    co_await boost::asio::async_connect(server_socket, endpoints, use_awaitable);
    
    co_await async_write(server_socket, buffer(client_data), use_awaitable);
    
    std::string server_data;
    co_await async_read_until(server_socket, dynamic_buffer(server_data), delimiter, use_awaitable);
    
    auto content_length = findContentLength(server_data);
    
    // Находим, где заканчиваются заголовки
    size_t header_end = server_data.find("\r\n\r\n");
    if (header_end == std::string::npos) {
      std::cerr << "Invalid response headers" << std::endl;
      co_return;
    }
    
    // Тело может быть уже в server_data после заголовков
    size_t body_start = header_end + 4; // +4 для \r\n\r\n
    size_t body_in_header = server_data.size() - body_start;
    
    // Отправляем заголовки клиенту
    co_await async_write(client_socket, buffer(server_data), use_awaitable);
    
    if (content_length) {
      // Вычисляем сколько еще нужно прочитать
      if (*content_length > body_in_header) {
        size_t remaining = *content_length - body_in_header;
        std::vector<char> remaining_body(remaining);
        co_await async_read(server_socket, buffer(remaining_body), 
                           boost::asio::transfer_exactly(remaining), 
                           use_awaitable);
        co_await async_write(client_socket, buffer(remaining_body), use_awaitable);
      }
    } else {
      // Чтение без Content-Length
      boost::system::error_code ec;
      while (!ec) {
        std::vector<char> chunk(1024);
        auto bytes = co_await server_socket.async_read_some(buffer(chunk), use_awaitable);
        if (bytes == 0) break;
        co_await async_write(client_socket, buffer(chunk.data(), bytes), use_awaitable);
      }
    }
  } catch (const std::exception& e) {
    std::cerr << "Session error: " << e.what() << std::endl;
  }
}

class Server
{
public:
  Server(io_service& io_service, short port)
    : io_service_(io_service)
    , acceptor_(io_service, tcp::endpoint(tcp::v4(), port))
    , socket_(io_service)
  {
    acceptor_.set_option(boost::asio::ip::tcp::acceptor::reuse_address(true));
    do_accept();
  }

private:
  void do_accept()
  {
    acceptor_.async_accept(socket_,
      [this](error_code ec)
      {
        if (!ec) {
          co_spawn(io_service_, 
            [socket = std::move(socket_), &io = io_service_]() mutable {
              return session(std::move(socket), io);
            },
            boost::asio::detached);
        }
        do_accept();
      }
    );
  }

  io_service& io_service_;
  tcp::acceptor acceptor_;
  tcp::socket socket_;
};

int main(int argc, char* argv[]) {
  try {
    if (argc != 2) {
      std::cerr << "Usage: proxy_server";
      std::cerr << " <listen_port>\n";
      return 1;
    }
    io_service io_service(1);
    Server server(io_service, std::atoi(argv[1]));
    io_service.run();

  } catch (const std::exception& e) {
    std::cerr << "Exception: " << e.what() << std::endl;
  }
}
