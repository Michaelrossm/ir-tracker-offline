#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include <Arduino.h>

// The shared String mock is std::string; add the number constructor.
struct PeerString : std::string {
  using std::string::string;
  PeerString() = default;
  PeerString(const std::string &value) : std::string(value) {}
  explicit PeerString(int value) : std::string(std::to_string(value)) {}
};
#define String PeerString

// Fake peer tracker: basic auth for every request, CSRF token for POST.
constexpr int HTTP_CODE_OK = 200;
std::vector<std::string> requests;
struct WiFiClient {};
struct HTTPClient {
  std::string url, password, csrf;
  String body;
  bool begin(WiFiClient &, const String &target) { url = target.c_str(); return true; }
  void setConnectTimeout(int) {}
  void setTimeout(int) {}
  void setAuthorization(const char *, const char *secret) { password = secret; }
  void addHeader(const char *, const String &value) { csrf = value.c_str(); }
  int send(const char *method) {
    requests.push_back(std::string(method) + " " + url);
    if (password != "peer-secret") return 401;
    if (std::string(method) == "POST" && csrf != "token123") return 403;
    body = url.find("admin-session") != std::string::npos
               ? String("{\"csrf_token\":\"token123\"}") : String("{}");
    return 200;
  }
  int GET() { return send("GET"); }
  int POST(const char *) { return send("POST"); }
  String getString() { return body; }
  void end() {}
};
// The token is the only field the helpers read.
String peerJsonString(const String &json, const char *) {
  return json.find("token123") != std::string::npos ? String("token123") : String();
}
#include "peer_selected.inc"

int main() {
  String body, error;
  assert(peerHttp("192.168.1.2", "/api/v1/ir-peer/start-receiver", true,
                  "peer-secret", body, error));
  assert(requests.size() == 2);
  requests.clear();
  assert(peerHttp("192.168.1.2", "/api/v1/ir-peer/status", false,
                  "peer-secret", body, error));
  assert(requests.size() == 1);
  requests.clear();
  // A wrong password costs the peer one attempt, not one per step.
  assert(!peerHttp("192.168.1.2", "/api/v1/ir-peer/send-reference", true,
                   "wrong", body, error));
  assert(error == String("peer_password") && requests.size() == 1);
  requests.clear();
  assert(!peerHttp("192.168.1.2", "/api/v1/ir-peer/status", false, "", body,
                   error));
  assert(error == String("peer_password_required") && requests.empty());
  puts("PASS: two-tracker test logs in to the peer");
}
