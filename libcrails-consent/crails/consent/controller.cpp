#include "controller.hpp"
#include "assets.hpp"
#include <crails/actions/controller.hpp>
#include <crails/params.hpp>
#include <crails/http_response.hpp>

using namespace std;
using namespace Crails;
using namespace Crails::Consent;

bool Crails::Consent::Controller::is_same_origin() const
{
  auto site = request.find("Sec-Fetch-Site");

  if (site == request.end())
  {
    auto origin = request.find(HttpHeader::origin);
    auto host   = request.find(HttpHeader::host);

    if (origin != request.end() && host != request.end())
    {
      const string value(origin->value()), name(host->value());

      return value == "https://" + name || value == "http://" + name;
    }
    return false;
  }
  return site->value() == "same-origin";
}

// Only paths of this site: anything else would let a link redirect visitors elsewhere
static string local_path(const string& path)
{
  const bool valid = !path.empty() && path[0] == '/' && path.compare(0, 2, "//") != 0
    && path.find('\\') == string::npos
    && none_of(path.begin(), path.end(), [](unsigned char c) { return c < 0x20 || c == 0x7f; });

  return valid ? path : "/";
}

set<string> Crails::Consent::Controller::accepted_categories(const Registry& registry, const string& decision)
{
  set<string> accepted;

  for (const Category& category : registry.categories())
  {
    if (decision == "accept" || (decision == "save" && params["allow_" + category.key].exists()))
      accepted.insert(category.key);
  }
  return accepted;
}

void Crails::Consent::Controller::update()
{
  if (is_same_origin())
  {
    const string decision = params["decision"].defaults_to<string>("");

    if (decision == "accept" || decision == "reject" || decision == "save")
    {
      const Registry& registry = Registry::singleton::require();
      const Choice choice(accepted_categories(registry, decision));

      response.add_header(HttpHeader::set_cookie, choice.set_cookie_header());
      // Remove the cookies of what is now refused. Those of other domains are out of reach.
      for (const auto& cookie : request_cookies(request))
      {
        for (const Tracker& tracker : registry.trackers())
        {
          if (!choice.allows(tracker.category))
          {
            for (const string& pattern : tracker.cookies)
            {
              if (cookie_matches(pattern, cookie.first))
                response.add_header(HttpHeader::set_cookie, cookie.first + "=;path=/;Max-Age=0");
            }
          }
        }
      }
      if (registry.on_choice)
        registry.on_choice(choice, request);
      redirect_to(local_path(params["return_to"].defaults_to<string>("/")));
    }
    else
      respond_with(HttpStatus::bad_request);
  }
  else
    respond_with(HttpStatus::forbidden);
}

void Crails::Consent::Controller::send_text(const string_view type, const string_view body)
{
  response.set_header(HttpHeader::content_type, type);
  response.set_response(HttpStatus::ok, body);
  close();
}

void Crails::Consent::Controller::show()
{
  response.set_header(HttpHeader::cache_control, "no-store");
  send_text("text/html; charset=utf-8", settings_page(request));
}

void Crails::Consent::Controller::script()
{
  send_text("text/javascript; charset=utf-8", script_source);
}

void Crails::Consent::Controller::stylesheet()
{
  send_text("text/css; charset=utf-8", stylesheet_source);
}

void Crails::Consent::mount(Router& router)
{
  router
    .match_action("GET",  "/consent",     Crails::Consent::Controller, show)
    .match_action("POST", "/consent",     Crails::Consent::Controller, update)
    .match_action("GET",  "/consent.js",  Crails::Consent::Controller, script)
    .match_action("GET",  "/consent.css", Crails::Consent::Controller, stylesheet);
}
