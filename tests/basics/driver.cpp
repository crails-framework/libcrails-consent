#include <crails/consent/controller.hpp>
#include <crails/consent/testing.hpp>
#include <crails/i18n.hpp>
#include <filesystem>
#include <crails/consent/cookie_consent_controller.hpp>
#include <crails/actions/controller.hpp>
#include <crails/request_handlers/action.hpp>
#include <crails/session_store/no_session_store.hpp>
#include <crails/context.hpp>
#include <crails/params.hpp>
#include <crails/server.hpp>

#undef NDEBUG
#include <cassert>

using namespace std;
using namespace Crails;
using namespace Crails::Consent;

struct TestServer : public Server
{
  SINGLETON_IMPLEMENTATION(TestServer, Server)
public:
  TestServer() {}
};

struct PageController : public CookieConsentController<>
{
  PageController(Context& context) : CookieConsentController(context) {}
  bool must_show_consent_banner() const override { return get_action_name() != "embed"; }

  void show()  { answer(); }
  void embed() { answer(); }
  void write()
  {
    write_cookie("analytics", "theme", "dark blue;x");
    answer();
  }
  void overwrite()
  {
    write_cookie("analytics", "theme", "light");
    response.set_response(HttpStatus::ok, read_cookie("analytics", "theme").value_or("(none)"));
    close();
  }
  void misdeclared()
  {
    int rejected = 0;

    try { write_cookie("analytics", "unknown", "1"); } catch (const std::invalid_argument&) { rejected++; }
    try { write_cookie("marketing", "theme", "1"); }   catch (const std::invalid_argument&) { rejected++; }
    response.set_response(HttpStatus::ok, to_string(rejected));
    close();
  }
  void read()
  {
    response.set_response(HttpStatus::ok, read_cookie("analytics", "theme").value_or("(none)"));
    close();
  }
  void answer()
  {
    response.set_response(HttpStatus::ok, string(vars.find("consent_banner") != vars.end() ? "banner" : "none"));
    close();
  }
};

struct TestRouter : public Router
{
  SINGLETON_IMPLEMENTATION(TestRouter, Router)
public:
  TestRouter()
  {
    mount(*this);
    match_action("GET", "/page",  PageController, show);
    match_action("GET", "/embed", PageController, embed);
    match_action("GET", "/write", PageController, write);
    match_action("GET", "/read",  PageController, read);
    match_action("GET", "/overwrite",   PageController, overwrite);
    match_action("GET", "/misdeclared", PageController, misdeclared);
  }
};

typedef map<string,string> Map;

static HttpRequest make_request(HttpVerb verb, const string& target, const Map& headers)
{
  HttpRequest request;

  request.method(verb);
  request.target(target);
  for (const auto& header : headers)
    request.set(header.first, header.second);
  return request;
}

static HttpResponse run(HttpVerb verb, const string& target, const Map& headers = {}, const Map& fields = {})
{
  auto request    = make_request(verb, target, headers);
  auto connection = make_shared<Connection>(Server::singleton::require(), request);
  auto context    = make_shared<Context>(Server::singleton::require(), *connection);
  bool handled    = false;

  for (const auto& field : fields)
    context->params[field.first] = field.second;
  ActionRequestHandler()(*context, [&handled](bool result) { handled = result; });
  // Localized controllers are coroutine controllers: let them complete
  Server::singleton::require().get_io_context().restart();
  Server::singleton::require().get_io_context().run();
  assert(handled);
  return context->response.get_raw_response();
}

static vector<string> set_cookies(const HttpResponse& response)
{
  vector<string> values;
  auto range = response.equal_range(HttpHeader::set_cookie);

  for (auto it = range.first ; it != range.second ; ++it)
    values.push_back(string(it->value()));
  return values;
}

int main()
{
  SingletonInstantiator<TestServer> server;
  SingletonInstantiator<TestRouter> router;
  SingletonInstantiator<NoSessionStore::Factory> sessions;
  SingletonInstantiator<Registry> consent("1");
  SingletonInstantiator<i18n::Settings> i18n_settings;
  // The files of the package, then the application's own texts
  const filesystem::path locales = filesystem::path(__FILE__).parent_path() / "../../locales";
  i18n_settings->directory = filesystem::canonical(locales).string();
  i18n_settings->default_locale = "en";
  i18n_settings->locales = {"en", "fr", "es"};
  for (const string locale : {"en", "fr", "es"})
    i18n_settings->t.add_locale(locale, locale + ".json");
  for (const string locale : {"en", "fr", "es"})
  {
    DataTree own, merged;

    own["consent.categories.marketing.title"] = "Marketing";
    own["consent.categories.marketing.description"] = "Advertising.";
    own["consent.categories.analytics.title"] = "Audience <b>";
    own["consent.categories.analytics.description"] = "Counts visits.";
    for (const string tracker : {"matomo", "pixel", "theme"})
    {
      for (const string field : {".name", ".provider", ".purpose", ".duration"})
        own["consent.trackers." + tracker + field] = tracker;
    }
    i18n_settings->t.data[locale].as_data().merge(own);
  }
  Registry& registry = *consent;
  const Map own = {{"Sec-Fetch-Site", "same-origin"}};
  auto page = [](const string& cookie) { return make_request(HttpVerb::get, "/a?b=\"<", {{"Cookie", cookie}}); };

  // Nothing optional declared: no banner
  assert(banner(page("")) == "");

  registry.declare_category({"analytics"});
  registry.declare_category({"marketing"});
  registry.declare({"matomo", "analytics", {"_pk_*"}});

  // The banner escapes what it prints, and pre-checks nothing
  const string html = banner(page(""));
  assert(html.find("Audience &lt;b&gt;") != string::npos);
  assert(html.find("/a?b=&quot;&lt;") != string::npos);
  assert(html.find(" checked") == string::npos);
  assert(!Choice(page("")).answered() && !Choice(page("")).allows("analytics"));
  assert(Choice(page("")).allows("necessary"));

  // Showing pages sets no cookie
  assert(set_cookies(run(HttpVerb::get, "/consent")).empty());
  assert(set_cookies(run(HttpVerb::get, "/consent.js")).empty());

  // The visitor's language is used, and each provided file is complete
  for (const auto& [locale, reject] : {pair<string, string>{"en", "Reject all"}, {"fr", "Tout refuser"}, {"es", "Rechazar todo"}})
  {
    const string page = run(HttpVerb::get, "/consent", {{"Accept-Language", locale}}).body();

    assert(page.find(reject) != string::npos);
    assert(page.find("lang=\"" + locale + '"') != string::npos);
    assert(page.find("consent.") == string::npos);
  }

  // The controller provides the banner to views, unless told not to
  assert(run(HttpVerb::get, "/page").body() == "banner");
  assert(run(HttpVerb::get, "/embed").body() == "none");

  // Cookies are only written and read once their category is allowed
  {
    const string allowed = "crails_consent=1:analytics";
    const string refused = "crails_consent=1:";
    auto written = [](const string& cookie)
    {
      vector<string> result;
      for (const string& header : set_cookies(run(HttpVerb::get, "/write", {{"Cookie", cookie}})))
        if (header.compare(0, 6, "theme=") == 0)
          result.push_back(header);
      return result;
    };
    auto read = [](const string& cookie) { return run(HttpVerb::get, "/read", {{"Cookie", cookie}}).body(); };

    registry.declare({"theme", "analytics", {"theme"}});
    assert(written("").empty() && written(refused).empty());
    const vector<string> headers = written(allowed);
    assert(headers.size() == 1);
    const string pair = headers[0].substr(0, headers[0].find(';'));

    // What is written, separators included, is read back unchanged
    assert(read(allowed + "; " + pair) == "dark blue;x");
    assert(read(refused + "; " + pair) == "(none)");
    assert(read(pair) == "(none)");
    assert(read(allowed) == "(none)");

    // A value written by the request is the one it reads back
    assert(run(HttpVerb::get, "/overwrite", {{"Cookie", allowed + "; theme=old"}}).body() == "light");
    assert(run(HttpVerb::get, "/overwrite", {{"Cookie", refused + "; theme=old"}}).body() == "(none)");

    // Undeclared cookies, or declared in another category, are rejected whatever the choice
    for (const string& cookie : {allowed, refused, string()})
      assert(run(HttpVerb::get, "/misdeclared", {{"Cookie", cookie}}).body() == "2");

    // Secure follows the registry's setting
    assert(headers[0].find(";Secure") != string::npos);
    registry.secure_cookie = false;
    assert(written(allowed).at(0).find(";Secure") == string::npos);
    registry.secure_cookie = true;
  }

  // After a POST, the visitor is not sent back to a path which may not answer a GET
  assert(banner(make_request(HttpVerb::post, "/form-target", {})).find("form-target") == string::npos);

  // Accept, reject, or choose
  auto decide = [&](const Map& fields) { return set_cookies(run(HttpVerb::post, "/consent", own, fields)).at(0); };
  auto read = [&](const string& header) { return Choice(page("x=1; " + header.substr(0, header.find(';')))); };

  Choice choice = read(decide({{"decision", "accept"}}));
  assert(choice.allows("analytics") && choice.allows("marketing"));
  choice = read(decide({{"decision", "reject"}, {"allow_analytics", "1"}}));
  assert(choice.answered() && !choice.allows("analytics") && !choice.allows("marketing"));
  choice = read(decide({{"decision", "save"}, {"allow_analytics", "1"}}));
  assert(choice.allows("analytics") && !choice.allows("marketing"));

  // Once answered, the banner is gone, until the version changes
  const string answer = decide({{"decision", "reject"}});
  const string cookie = answer.substr(0, answer.find(';'));
  assert(banner(page(cookie)) == "");
  registry.declare({"pixel", "marketing", {"_px"}});
  assert(banner(page(cookie)) == "");
  Registry::singleton::finalize();
  Registry::singleton::initialize("2");
  Registry& updated = *consent;
  updated.declare_category({"analytics"});
  updated.declare_category({"marketing"});
  updated.declare({"matomo", "analytics", {"_pk_*"}});
  updated.declare({"pixel", "marketing", {"_px"}});
  assert(banner(page(cookie)) != "");

  // Refusing removes the cookies of what is refused, and only those
  {
    Map headers = own;
    headers["Cookie"] = "_pk_id=1; _px=2; other=3";
    const auto response = run(HttpVerb::post, "/consent", headers, {{"decision", "reject"}});
    const auto cookies = set_cookies(response);
    assert(cookies.size() == 3);
    assert(cookies[1] == "_pk_id=;path=/;Max-Age=0" && cookies[2] == "_px=;path=/;Max-Age=0");
    assert(undeclared_cookies(response).empty());
  }

  // Other sites cannot choose for the visitor
  for (const Map& headers : vector<Map>{{}, {{"Sec-Fetch-Site", "cross-site"}}, {{"Sec-Fetch-Site", "same-site"}},
                                        {{"Origin", "https://evil.test"}, {"Host", "site.test"}}})
  {
    const auto response = run(HttpVerb::post, "/consent", headers, {{"decision", "accept"}});
    assert(response.result() == HttpStatus::forbidden && set_cookies(response).empty());
  }
  assert(run(HttpVerb::post, "/consent", {{"Origin", "https://site.test"}, {"Host", "site.test"}},
             {{"decision", "accept"}}).result() == HttpStatus::see_other);

  // Never redirects outside of the site
  for (const char* target : {"https://evil.test", "//evil.test", "/\\evil.test", "/a\r\nX: 1", ""})
  {
    const auto response = run(HttpVerb::post, "/consent", own, {{"decision", "reject"}, {"return_to", target}});
    assert(response[HttpHeader::location] == "/");
  }

  // Undeclared cookies are reported
  HttpResponse response;
  response.insert(HttpHeader::set_cookie, "crails=x");
  response.insert(HttpHeader::set_cookie, "spy=1");
  assert(undeclared_cookies(response) == vector<string>{"spy"});
  return 0;
}
