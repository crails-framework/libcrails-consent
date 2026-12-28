#pragma once
#include "registry.hpp"

namespace Crails::Consent
{
  // For the application's tests: the cookies a response sets without having declared them
  inline std::vector<std::string> undeclared_cookies(const HttpResponse& response)
  {
    std::vector<std::string> names;
    auto range = response.equal_range(HttpHeader::set_cookie);

    for (auto it = range.first ; it != range.second ; ++it)
    {
      const std::string value(it->value());
      const std::string name = value.substr(0, value.find('='));

      if (!name.empty() && !Registry::singleton::require().is_declared_cookie(name))
        names.push_back(name);
    }
    return names;
  }
}
