#include <boost/beast/websocket.hpp>
#include <boost/beast/core/buffers_to_string.hpp>
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>

#include <iostream>
#include <string>

int main()
{
    // Normal boost::asio setup
    std::string const host = "stream246.forexpros.com";
    boost::asio::io_context ioctx;
    boost::asio::ssl::context m_ssl{boost::asio::ssl::context::sslv23_client};
    boost::beast::websocket::stream<boost::asio::ssl::stream<boost::asio::ip::tcp::socket>> ws(ioctx ,m_ssl);

    boost::asio::ip::tcp::resolver r(ioctx);
        SSL_set_tlsext_host_name(ws.next_layer().native_handle() , host.c_str())  ;

    boost::asio::connect(ws.next_layer().next_layer(),
        r.resolve(boost::asio::ip::tcp::resolver::query{host, "443"}));

    using namespace boost::beast::websocket;

    // WebSocket connect and send message using beast
    // stream<boost::asio::ip::tcp::socket&> ws(sock);
        boost::asio::streambuf sb;

    std::cout << "step1" << std::endl;
        std::cout << "step2" << std::endl;

    // ws.accept();
    // ws.read(sb);
    // std::cout << boost::beast::buffers_to_string(sb.data()) << "\n";
    ws.handshake(host, "/echo/134/ab768955/websocket");
    ws.write(boost::asio::buffer("[\"{{\\\"_event\\\":\\\"bulk-subscribe\\\",\\\"tzID\\\":\\\"8\\\",\\\"message\\\":\\\"pid-945629:\\\"}}\"]"));

    // Receive WebSocket message, print and close using beast
    // detail::opcode op;
    // ws.close(close_code::normal);
    // ws.close();
}