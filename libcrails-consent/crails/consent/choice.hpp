#pragma once
#include "registry.hpp"
#include <map>
#include <set>

namespace Crails::Consent
{
  class Choice
  {
  public:
    Choice() {}
    explicit Choice(const HttpRequest&);
    explicit Choice(const std::set<std::string>& accepted);

    bool answered() const { return has_answer; }
    bool allows(std::string_view category) const;
    const std::set<std::string>& accepted_categories() const { return accepted; }
    std::string set_cookie_header() const;

  private:
    bool has_answer = false;
    std::set<std::string> accepted;
  };

  std::map<std::string, std::string> request_cookies(const HttpRequest&);
}
