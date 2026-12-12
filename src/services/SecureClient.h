#pragma once
// HTTPS client that verifies the server certificate with the ESP-IDF certificate bundle (common
// CAs). Used for every HTTPS request.
//
// The core forgets the bundle whenever a connection is closed (stop_ssl_socket() wipes the whole
// TLS context), and HTTPClient reconnects for a redirect to another host. So the bundle is attached
// again before every connect (GitHub's release downloads redirect to another host).
#include <NetworkClientSecure.h>

class SecureClient : public NetworkClientSecure {
public:
  int connect(const char* host, uint16_t port, int32_t timeout) override;
  using NetworkClientSecure::connect;
};
