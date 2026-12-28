#pragma once
#include <crails/http.hpp>
#include <crails/utils/singleton.hpp>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace Crails::Consent
{
  // Trackers of this category are exempt from consent: they are never asked about
  inline const std::string necessary = "necessary";

  // Texts come from libcrails-i18n, under keys deduced from what is declared here:
  // consent.categories.<key>.{title,description}
  // consent.trackers.<key>.{name,provider,purpose,duration}
  struct Category
  {
    std::string key; // lowercase letters, digits, '-' and '_'
  };

  // A cookie, a script, a pixel, a local storage entry, an embedded frame...
  struct Tracker
  {
    std::string key; // same characters as a category's
    std::string category;
    std::vector<std::string> cookies; // names, a trailing '*' matches any suffix
  };

  class Choice;

  class Registry
  {
    SINGLETON(Registry)
    explicit Registry(const std::string& version);
  public:
    void declare_category(const Category&);
    void declare(const Tracker&);

    const std::vector<Category>& categories() const { return category_list; }
    const std::vector<Tracker>&  trackers() const { return tracker_list; }
    const Category*              find_category(std::string_view key) const;
    bool                         requires_consent() const;
    bool                         is_declared_cookie(std::string_view name) const;
    bool                         is_declared_cookie(std::string_view name, std::string_view category) const;
    const std::string&           version() const { return current_version; }

    std::function<void (const Choice&, const HttpRequest&)> on_choice;
    bool secure_cookie = true;

  private:
    const std::string     current_version;
    std::vector<Category> category_list;
    std::vector<Tracker>  tracker_list;
  };

  bool cookie_matches(std::string_view pattern, std::string_view name);
}
