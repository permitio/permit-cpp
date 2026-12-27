#include "core/endpoint.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <ostream>
#include <stdexcept>
#include <string>

namespace permit::test {
namespace {

using detail::Endpoint;
using detail::proxy_for;
using detail::ProxyFrom;
using testing::AllOf;
using testing::HasSubstr;
using testing::Not;
using testing::StartsWith;
using testing::ThrowsMessage;

Endpoint api(const std::string& url) {
  return Endpoint::parse(Endpoint::Kind::api, "api_url", url);
}
Endpoint pdp(const std::string& url) {
  return Endpoint::parse(Endpoint::Kind::pdp, "pdp_url", url);
}

struct BaseUrl {
  std::string url;
  std::string base;
  std::string address;
};
std::ostream& operator<<(std::ostream& out, const BaseUrl& url) { return out << url.url; }

class EndpointUrlTest : public testing::TestWithParam<BaseUrl> {};

TEST_P(EndpointUrlTest, LosesTheSlashesAtItsEnd) {
  const Endpoint endpoint = api(GetParam().url);
  EXPECT_EQ(endpoint.base(), GetParam().base);
  EXPECT_EQ(endpoint.address(), GetParam().address);
}

INSTANTIATE_TEST_SUITE_P(
    Endpoint, EndpointUrlTest,
    testing::Values(
        BaseUrl{"https://api.permit.io", "https://api.permit.io", "https://api.permit.io"},
        BaseUrl{"https://api.permit.io/", "https://api.permit.io", "https://api.permit.io"},
        BaseUrl{"https://proxy.example.com/a%20b//", "https://proxy.example.com/a%20b",
                "https://proxy.example.com"},
        BaseUrl{"HTTP://LocalHost:7766", "HTTP://LocalHost:7766", "HTTP://LocalHost:7766"},
        BaseUrl{"http://[::1]:7766/x", "http://[::1]:7766/x", "http://[::1]:7766"},
        BaseUrl{"http://[2001:db8::1]", "http://[2001:db8::1]", "http://[2001:db8::1]"},
        BaseUrl{"http://[::]", "http://[::]", "http://[::]"},
        BaseUrl{"http://[1:2:3:4:5:6:7:ABCD]", "http://[1:2:3:4:5:6:7:ABCD]",
                "http://[1:2:3:4:5:6:7:ABCD]"},
        BaseUrl{"http://[1:2:3:4:5:6:7::]", "http://[1:2:3:4:5:6:7::]", "http://[1:2:3:4:5:6:7::]"},
        BaseUrl{"http://[::ffff:192.0.2.1]:1", "http://[::ffff:192.0.2.1]:1",
                "http://[::ffff:192.0.2.1]:1"},
        BaseUrl{"http://my_pdp:1", "http://my_pdp:1", "http://my_pdp:1"},
        BaseUrl{"http://pdp.:65535/a/b", "http://pdp.:65535/a/b", "http://pdp.:65535"},
        BaseUrl{"http://10.0.0.1/.a/..b", "http://10.0.0.1/.a/..b", "http://10.0.0.1"},
        BaseUrl{"http://3f2a1b9c0d4e:1", "http://3f2a1b9c0d4e:1", "http://3f2a1b9c0d4e:1"},
        BaseUrl{"http://10.0.0.1.example.com", "http://10.0.0.1.example.com",
                "http://10.0.0.1.example.com"}));

class RefusedEndpointTest : public testing::TestWithParam<const char*> {};

TEST_P(RefusedEndpointTest, IsNotInTheError) {
  EXPECT_THAT([] { static_cast<void>(api(GetParam())); },
              ThrowsMessage<std::invalid_argument>(
                  AllOf(StartsWith("api_url "), Not(HasSubstr("hunter2")))));
}

INSTANTIATE_TEST_SUITE_P(
    Endpoint, RefusedEndpointTest,
    testing::Values("", "/", "api.permit.io", "ftp://api.permit.io", "https:", "https://",
                    "http://", "http:///", "http://?", "http://#", "http://:7766",
                    "http:api.permit.io", "http:/api.permit.io", "http:\\\\api.permit.io",
                    "http://api.permit.io\\@evil.example", "//api.permit.io", "file:///etc/hosts",
                    "https://api.permit.io?", "https://api.permit.io#", "https:///v2",
                    "https://user:hunter2@api.permit.io", "https://hunter2@api.permit.io",
                    "https://api.permit.io?token=hunter2", "https://api.permit.io/x?token=hunter2",
                    "https://api.permit.io#hunter2", "https://api.permit.io/a/../hunter2",
                    "https://api.permit.io/a/./hunter2", "https://api.permit.io/a//hunter2",
                    "https://api.permit.io/hunter2/..", "https://api.permit.io/hunter2 ",
                    " https://api.permit.io", "https://api.permit.io\n",
                    "https://api.permit.io/\r\nhunter2", "https://api.permit.io/{hunter2}",
                    "https://api.permit.io/%zz", "https://api.permit.io/%2hunter2",
                    "https://api.permit.io/a%20b/%2", "https://api.permit.io/%",
                    "https://\xC3\xA9.example.com"));

INSTANTIATE_TEST_SUITE_P(Host, RefusedEndpointTest,
                         testing::Values("http://localhost:0", "http://localhost:70000",
                                         "http://localhost:65536", "http://localhost:-1",
                                         "http://localhost:+1", "http://localhost:7766x",
                                         "http://localhost:", "http://localhost:1:2",
                                         "http://.example.com", "http://a..example.com", "http://.",
                                         "http://a%2Fhunter2", "http://a,b", "http://[]",
                                         "http://[localhost]", "http://[::1]x", "http://[::1]:0",
                                         "http://[::1%25eth0]", "http://::1"));

// libcurl reads 10.0.1 as 10.0.0.1, and a number that starts with 0 as octal: 127.0.0.010 is
// 127.0.0.8.
INSTANTIATE_TEST_SUITE_P(Ipv4, RefusedEndpointTest,
                         testing::Values("http://10.0.0.256:7766", "http://999.1.1.1",
                                         "http://10.0.0.1.1", "http://10.0.1:7766", "http://10.1",
                                         "http://10", "http://127.0.0", "http://127.0.0.256",
                                         "http://127.0.0.010", "http://0127.0.0.1",
                                         "http://10.0.1.:7766", "http://pdp.1", "http://0x7f.1"));

INSTANTIATE_TEST_SUITE_P(Ipv6, RefusedEndpointTest,
                         testing::Values("http://[1::2::3]:7766", "http://[:::]", "http://[:]",
                                         "http://[1:2:3]", "http://[1:2:3:4:5:6:7:8:9]",
                                         "http://[1:2:3:4:5:6:7:8::]", "http://[12345::]",
                                         "http://[:1:2:3:4:5:6:7]", "http://[1:2:3:4:5:6:7:]",
                                         "http://[1::2:]", "http://[::1.2.3]",
                                         "http://[::256.0.0.1]", "http://[::01.0.0.1]",
                                         "http://[1.2.3.4::]", "http://[1:2:3:4:5:6:7:1.2.3.4]"));

TEST(EndpointTest, SaysWhatIsWrong) {
  const auto says = [](const char* text) {
    return ThrowsMessage<std::invalid_argument>(HasSubstr(text));
  };
  EXPECT_THAT([] { static_cast<void>(api("a b")); }, says("Check it for spaces and line breaks"));
  EXPECT_THAT([] { static_cast<void>(api("api.permit.io")); },
              says("must start with http:// or https://"));
  EXPECT_THAT([] { static_cast<void>(api("https://a@b")); },
              says("must not have a user name or a password"));
  EXPECT_THAT([] { static_cast<void>(api("https://b:0")); }, says("needs a valid host"));
  // It is not a parameter above, because CMake 3.22 can't read a name with an open bracket.
  EXPECT_THAT([] { static_cast<void>(api("http://[::1")); }, says("needs a valid host"));
  EXPECT_THAT([] { static_cast<void>(api("https://b?x")); }, says("must not have a query"));
  EXPECT_THAT([] { static_cast<void>(api("https://b/50%")); },
              says("without two hexadecimal digits"));
  EXPECT_THAT([] { static_cast<void>(api("https://b/../c")); },
              says("must not have an empty segment"));
}

TEST(EndpointTest, KnowsTheHostsOfThisMachine) {
  for (const char* url :
       {"http://localhost:7766", "http://LOCALHOST", "http://localhost.:7766", "http://127.0.0.1",
        "http://127.0.0.1.:80", "http://127.255.1.2:7766/x", "http://[::1]:7766"}) {
    EXPECT_TRUE(pdp(url).is_loopback()) << url;
  }
  for (const char* url :
       {"http://pdp:7766", "http://localhost.example.com", "http://127.0.0.1.example.com",
        "http://128.0.0.1", "http://[::2]", "http://notlocalhost"}) {
    EXPECT_FALSE(pdp(url).is_loopback()) << url;
  }
}

TEST(EndpointTest, KnowsTheCloudPdp) {
  EXPECT_TRUE(pdp("https://cloudpdp.api.permit.io").is_cloud_pdp());
  EXPECT_TRUE(pdp("https://CloudPDP.api.permit.io.:443/").is_cloud_pdp());
  EXPECT_FALSE(pdp("https://cloudpdp.api.permit.io.example.com").is_cloud_pdp());
  EXPECT_FALSE(pdp("https://pdp.example.com").is_cloud_pdp());
  EXPECT_FALSE(api("https://cloudpdp.api.permit.io").is_cloud_pdp());
}

TEST(EndpointTest, KnowsHttps) {
  EXPECT_TRUE(api("HTTPS://api.permit.io").is_https());
  EXPECT_FALSE(api("http://api.permit.io").is_https());
}

TEST(EndpointTest, AProxyInCodeIsUsedExceptForAPdpOnThisMachine) {
  for (const char* scheme : {"http", "https"}) {
    const std::string start = std::string(scheme) + "://";
    EXPECT_EQ(proxy_for(api(start + "api.permit.io"), true), ProxyFrom::code);
    EXPECT_EQ(proxy_for(api(start + "localhost:8000"), true), ProxyFrom::code);
    EXPECT_EQ(proxy_for(pdp(start + "pdp.example.com"), true), ProxyFrom::code);
    EXPECT_EQ(proxy_for(pdp(start + "localhost:7766"), true), ProxyFrom::nowhere);
  }
}

TEST(EndpointTest, TheEnvironmentHasTheProxyOnlyForHttpsOfAnotherHost) {
  for (const auto& parse : {api, pdp}) {
    EXPECT_EQ(proxy_for(parse("https://api.permit.io"), false), ProxyFrom::environment);
    EXPECT_EQ(proxy_for(parse("http://api.permit.io"), false), ProxyFrom::nowhere);
    EXPECT_EQ(proxy_for(parse("https://localhost:7766"), false), ProxyFrom::nowhere);
    EXPECT_EQ(proxy_for(parse("http://localhost:7766"), false), ProxyFrom::nowhere);
  }
}

}  // namespace
}  // namespace permit::test
