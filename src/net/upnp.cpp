#include "net/upnp.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <winhttp.h>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <string>
#include <vector>

namespace net {
namespace {

struct WinHttpHandle {
    HINTERNET h = nullptr;
    ~WinHttpHandle() { if (h) WinHttpCloseHandle(h); }
    explicit operator bool() const { return h != nullptr; }
};

std::wstring wide(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring out(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), out.data(), n);
    return out;
}

bool httpRequest(const std::string& url, const std::string& method, const std::string& headers,
                 const std::string& body, std::string& response, int timeoutMs = 2500) {
    const std::wstring wurl = wide(url);
    URL_COMPONENTS uc{sizeof uc};
    wchar_t host[256]{}, path[1024]{};
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return false;

    WinHttpHandle session{WinHttpOpen(L"ValEngine/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0)};
    if (!session) return false;
    WinHttpSetTimeouts(session.h, timeoutMs, timeoutMs, timeoutMs, timeoutMs);

    WinHttpHandle conn{WinHttpConnect(session.h, host, uc.nPort, 0)};
    if (!conn) return false;
    const DWORD flags = uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    WinHttpHandle req{WinHttpOpenRequest(conn.h, wide(method).c_str(), path, nullptr, nullptr, nullptr, flags)};
    if (!req) return false;

    const std::wstring whdr = wide(headers);
    const BOOL sent = WinHttpSendRequest(
        req.h,
        whdr.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : whdr.c_str(),
        DWORD(-1L),
        body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data()),
        DWORD(body.size()),
        DWORD(body.size()),
        0);
    if (!sent || !WinHttpReceiveResponse(req.h, nullptr)) return false;

    DWORD status = 0, slen = sizeof status;
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &slen, nullptr);
    if (status < 200 || status >= 300) return false;

    response.clear();
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(req.h, &avail) && avail > 0) {
        const size_t prev = response.size();
        response.resize(prev + avail);
        DWORD read = 0;
        if (!WinHttpReadData(req.h, response.data() + prev, avail, &read)) break;
        response.resize(prev + read);
        if (response.size() > 262144) break;
    }
    return true;
}

// Finds candidate UPnP IGD description URLs via SSDP M-SEARCH.
// Collects multiple replies so non-router devices (e.g. Hue bridges, TVs) cannot shadow the gateway.
std::vector<std::string> discoverIgdLocations() {
    std::vector<std::string> urls;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return urls;

    sockaddr_in dst{};
    dst.sin_family = AF_INET;
    dst.sin_port = htons(1900);
    inet_pton(AF_INET, "239.255.255.250", &dst.sin_addr);

    for (const char* st : {"urn:schemas-upnp-org:device:InternetGatewayDevice:1",
                           "urn:schemas-upnp-org:device:InternetGatewayDevice:2"}) {
        const std::string search =
            "M-SEARCH * HTTP/1.1\r\n"
            "HOST: 239.255.255.250:1900\r\n"
            "MAN: \"ssdp:discover\"\r\n"
            "MX: 1\r\n"
            "ST: " + std::string(st) + "\r\n\r\n";
        sendto(s, search.data(), int(search.size()), 0, reinterpret_cast<const sockaddr*>(&dst), sizeof dst);
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(1200);
    char buf[2048];
    for (int iter = 0; iter < 24; iter++) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) break;
        const auto remUs = std::chrono::duration_cast<std::chrono::microseconds>(deadline - now).count();
        fd_set rd{};
        FD_ZERO(&rd);
        FD_SET(s, &rd);
        timeval tv{long(remUs / 1000000), long(remUs % 1000000)};
        if (select(0, &rd, nullptr, nullptr, &tv) <= 0) break;
        const int n = recvfrom(s, buf, sizeof(buf) - 1, 0, nullptr, nullptr);
        if (n <= 0) break;
        buf[n] = '\0';
        std::string resp(buf, size_t(n));
        std::string low = resp;
        for (char& c : low) c = char(std::tolower(static_cast<unsigned char>(c)));
        const size_t pos = low.find("location:");
        if (pos == std::string::npos) continue;
        size_t start = pos + 9;
        while (start < resp.size() && (resp[start] == ' ' || resp[start] == '\t')) start++;
        size_t end = resp.find_first_of("\r\n", start);
        std::string loc = resp.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (!loc.empty() && std::find(urls.begin(), urls.end(), loc) == urls.end()) urls.push_back(std::move(loc));
    }
    closesocket(s);
    return urls;
}

std::string xmlTag(const std::string& xml, const std::string& tag) {
    const std::string open = "<" + tag + ">";
    const std::string close = "</" + tag + ">";
    const size_t a = xml.find(open);
    if (a == std::string::npos) return {};
    const size_t b = xml.find(close, a + open.size());
    if (b == std::string::npos) return {};
    return xml.substr(a + open.size(), b - (a + open.size()));
}

bool findControlUrl(const std::string& descUrl, std::string& controlUrl, std::string& serviceType) {
    std::string xml;
    if (!httpRequest(descUrl, "GET", "", "", xml, 2000)) return false;
    for (const char* st : {"urn:schemas-upnp-org:service:WANIPConnection:1",
                           "urn:schemas-upnp-org:service:WANIPConnection:2",
                           "urn:schemas-upnp-org:service:WANPPPConnection:1"}) {
        const size_t pos = xml.find(st);
        if (pos == std::string::npos) continue;
        const size_t end = xml.find("</service>", pos);
        if (end == std::string::npos) continue;
        const std::string block = xml.substr(pos, end - pos);
        std::string ctrl = xmlTag(block, "controlURL");
        if (ctrl.empty()) continue;
        serviceType = st;
        if (ctrl.rfind("http://", 0) == 0 || ctrl.rfind("https://", 0) == 0) {
            controlUrl = ctrl;
        } else {
            const size_t schemeEnd = descUrl.find("://");
            const size_t slash = schemeEnd == std::string::npos ? std::string::npos : descUrl.find('/', schemeEnd + 3);
            const std::string origin = slash == std::string::npos ? descUrl : descUrl.substr(0, slash);
            if (!ctrl.empty() && ctrl[0] != '/') ctrl = "/" + ctrl;
            controlUrl = origin + ctrl;
        }
        return true;
    }
    return false;
}

bool soapAddPortMapping(const std::string& controlUrl, const std::string& serviceType,
                        const std::string& lanIp, uint16_t port) {
    const std::string pstr = std::to_string(port);
    const std::string body =
        "<?xml version=\"1.0\"?>"
        "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
        "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
        "<s:Body><u:AddPortMapping xmlns:u=\"" + serviceType + "\">"
        "<NewRemoteHost></NewRemoteHost>"
        "<NewExternalPort>" + pstr + "</NewExternalPort>"
        "<NewProtocol>UDP</NewProtocol>"
        "<NewInternalPort>" + pstr + "</NewInternalPort>"
        "<NewInternalClient>" + lanIp + "</NewInternalClient>"
        "<NewEnabled>1</NewEnabled>"
        "<NewPortMappingDescription>ValEngine Private Room</NewPortMappingDescription>"
        "<NewLeaseDuration>3600</NewLeaseDuration>"
        "</u:AddPortMapping></s:Body></s:Envelope>";
    const std::string hdrs =
        "Content-Type: text/xml; charset=\"utf-8\"\r\n"
        "SOAPAction: \"" + serviceType + "#AddPortMapping\"\r\n";
    std::string resp;
    return httpRequest(controlUrl, "POST", hdrs, body, resp, 2000);
}

std::optional<std::array<uint8_t, 4>> soapExternalIp(const std::string& controlUrl, const std::string& serviceType) {
    const std::string body =
        "<?xml version=\"1.0\"?>"
        "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
        "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
        "<s:Body><u:GetExternalIPAddress xmlns:u=\"" + serviceType + "\"/>"
        "</s:Body></s:Envelope>";
    const std::string hdrs =
        "Content-Type: text/xml; charset=\"utf-8\"\r\n"
        "SOAPAction: \"" + serviceType + "#GetExternalIPAddress\"\r\n";
    std::string resp;
    if (!httpRequest(controlUrl, "POST", hdrs, body, resp, 2000)) return std::nullopt;
    return parseIpv4(xmlTag(resp, "NewExternalIPAddress"));
}

}  // namespace

std::optional<std::array<uint8_t, 4>> localLanIpv4() {
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return std::nullopt;
    sockaddr_in dst{};
    dst.sin_family = AF_INET;
    dst.sin_port = htons(53);
    inet_pton(AF_INET, "8.8.8.8", &dst.sin_addr);
    std::optional<std::array<uint8_t, 4>> result;
    if (connect(s, reinterpret_cast<const sockaddr*>(&dst), sizeof dst) == 0) {
        sockaddr_in local{};
        int len = sizeof local;
        if (getsockname(s, reinterpret_cast<sockaddr*>(&local), &len) == 0) {
            const uint8_t* b = reinterpret_cast<const uint8_t*>(&local.sin_addr.s_addr);
            result = std::array<uint8_t, 4>{b[0], b[1], b[2], b[3]};
        }
    }
    closesocket(s);
    return result;
}

NetworkInfo discoverAndForward(uint16_t port) {
    NetworkInfo info;
    if (const auto lan = localLanIpv4()) info.lan = Endpoint{*lan, port};

    for (const std::string& loc : discoverIgdLocations()) {
        std::string ctrl, st;
        if (!findControlUrl(loc, ctrl, st)) continue;
        if (info.lan) info.upnpMapped = soapAddPortMapping(ctrl, st, info.lan->ipString(), port);
        if (const auto ext = soapExternalIp(ctrl, st)) info.external = Endpoint{*ext, port};
        if (info.upnpMapped || info.external) break;
    }

    if (!info.external) {
        std::string ipText;
        if (httpRequest("https://api.ipify.org", "GET", "", "", ipText, 2500)) {
            while (!ipText.empty() && std::isspace(static_cast<unsigned char>(ipText.back()))) ipText.pop_back();
            if (const auto ext = parseIpv4(ipText)) info.external = Endpoint{*ext, port};
        }
    }

    if (info.upnpMapped && info.external)
        info.note = "UPnP opened UDP " + std::to_string(port) + " (" + info.external->toString() + ")";
    else if (info.external)
        info.note = "No UPnP router found; forward UDP " + std::to_string(port) + " or use LAN/VPN";
    else
        info.note = "LAN-only code ready (no external IP detected)";
    return info;
}

}  // namespace net
