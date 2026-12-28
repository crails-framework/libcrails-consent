#include "choice.hpp"
#include <crails/utils/cookies.hpp>

using namespace std;
using namespace Crails;
using namespace Crails::Consent;

static const string cookie_name = "crails_consent";

map<string, string> Crails::Consent::request_cookies(const HttpRequest& request)
{
  map<string, string> cookies;
  auto header = request.find(HttpHeader::cookie);

  if (header != request.end())
  {
    split_cookies(string(header->value()), [&cookies](string_view name, string_view value)
    {
      cookies.emplace(name, value); // not decoded
      return true;
    });
  }
  return cookies;
}

Choice::Choice(const set<string>& accepted) : has_answer(true)
{
  for (const string& key : accepted)
  {
    if (key != necessary && Registry::singleton::require().find_category(key))
      this->accepted.insert(key);
  }
}

// The cookie reads `version:category.category`
Choice::Choice(const HttpRequest& request)
{
  const auto cookies = request_cookies(request);
  const auto cookie  = cookies.find(cookie_name);

  if (cookie == cookies.end())
    return ;
  const string& value = cookie->second;
  size_t start = value.find(':');

  if (start == string::npos || value.substr(0, start) != Registry::singleton::require().version())
    return ;
  has_answer = true;
  while (++start < value.size())
  {
    size_t end = value.find('.', start);
    if (end == string::npos)
      end = value.size();
    const string key = value.substr(start, end - start);

    if (key != necessary && Registry::singleton::require().find_category(key))
      accepted.insert(key);
    start = end;
  }
}

bool Choice::allows(string_view category) const
{
  return category == necessary || accepted.count(string(category)) > 0;
}

string Choice::set_cookie_header() const
{
  string header = cookie_name + '=' + Registry::singleton::require().version() + ':';
  bool first = true;

  for (const string& key : accepted)
  {
    header += (first ? "" : ".") + key;
    first = false;
  }
  header += ";path=/;Max-Age=15552000;SameSite=Lax;HttpOnly";
  if (Registry::singleton::require().secure_cookie)
    header += ";Secure";
  return header;
}
