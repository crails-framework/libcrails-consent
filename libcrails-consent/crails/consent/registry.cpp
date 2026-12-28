#include "registry.hpp"
#include <algorithm>
#include <stdexcept>

using namespace std;
using namespace Crails::Consent;

Registry::Registry(const string& version) : current_version(version)
{
  const bool valid = !version.empty()
    && version.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_") == string::npos;

  if (!valid)
    throw invalid_argument("Crails::Consent: invalid version `" + version + '`');
  category_list = {{necessary}};
  tracker_list = {
    {"session", necessary, {"crails"}},
    {"consent", necessary, {"crails_consent"}}
  };
}

static bool is_key(const string& key)
{
  return !key.empty() && key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_") == string::npos;
}

void Registry::declare_category(const Category& category)
{
  if (!is_key(category.key) || find_category(category.key))
    throw invalid_argument("Crails::Consent: invalid or duplicate category `" + category.key + '`');
  category_list.push_back(category);
}

void Registry::declare(const Tracker& tracker)
{
  if (!is_key(tracker.key))
    throw invalid_argument("Crails::Consent: invalid tracker key `" + tracker.key + '`');
  if (!find_category(tracker.category))
    throw invalid_argument("Crails::Consent: unknown category `" + tracker.category + "` for " + tracker.key);
  tracker_list.push_back(tracker);
}

const Category* Registry::find_category(string_view key) const
{
  for (const Category& category : category_list)
  {
    if (category.key == key)
      return &category;
  }
  return nullptr;
}

bool Registry::requires_consent() const
{
  return any_of(tracker_list.begin(), tracker_list.end(),
                [](const Tracker& tracker) { return tracker.category != necessary; });
}

bool Crails::Consent::cookie_matches(string_view pattern, string_view name)
{
  if (!pattern.empty() && pattern.back() == '*')
    return name.substr(0, pattern.size() - 1) == pattern.substr(0, pattern.size() - 1);
  return pattern == name;
}

static bool declares(const Tracker& tracker, string_view name)
{
  return any_of(tracker.cookies.begin(), tracker.cookies.end(),
                [name](const string& pattern) { return cookie_matches(pattern, name); });
}

bool Registry::is_declared_cookie(string_view name) const
{
  return any_of(tracker_list.begin(), tracker_list.end(),
                [name](const Tracker& tracker) { return declares(tracker, name); });
}

bool Registry::is_declared_cookie(string_view name, string_view category) const
{
  return any_of(tracker_list.begin(), tracker_list.end(), [name, category](const Tracker& tracker)
  {
    return tracker.category == category && declares(tracker, name);
  });
}
