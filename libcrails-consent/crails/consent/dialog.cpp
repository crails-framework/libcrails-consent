#include "dialog.hpp"
#include <crails/i18n.hpp>

using namespace std;
using namespace Crails;
using namespace Crails::Consent;

static string escape(const string& value)
{
  string result;

  for (char c : value)
  {
    switch (c)
    {
    case '&':  result += "&amp;";  break ;
    case '<':  result += "&lt;";   break ;
    case '>':  result += "&gt;";   break ;
    case '"':  result += "&quot;"; break ;
    case '\'': result += "&#39;";  break ;
    default:   result += c;
    }
  }
  return result;
}

static string text(const string& key)
{
  return escape(i18n::t("consent." + key));
}

static string button(const string& decision, const string& label_key)
{
  return "<button type=\"submit\" name=\"decision\" value=\"" + decision + "\">" + text(label_key) + "</button>";
}

static string choices(const Choice& choice)
{
  string html;

  for (const Category& category : Registry::singleton::require().categories())
  {
    if (category.key == necessary)
      continue ;
    // Boxes are only checked for what the visitor already accepted
    html += "<label><input type=\"checkbox\" name=\"allow_" + category.key + "\" value=\"1\""
          + (choice.allows(category.key) ? " checked" : "") + "> <strong>"
          + text("categories." + category.key + ".title") + "</strong> " + text("categories." + category.key + ".description") + "</label>";
  }
  return html;
}

static string form(const Choice& choice, const string& return_to, bool open)
{
  return "<form class=\"crails-consent-form\" method=\"post\" action=\"/consent\" data-turbo=\"false\">"
         "<input type=\"hidden\" name=\"return_to\" value=\"" + escape(return_to) + "\">"
       + button("accept", "accept_all") + button("reject", "reject_all")
       + "<details" + (open ? " open" : "") + "><summary>" + text("customize") + "</summary>"
       + choices(choice) + button("save", "save") + "</details></form>";
}

string Crails::Consent::banner(const HttpRequest& request)
{
  const Choice choice(request);

  if (!Registry::singleton::require().requires_consent() || choice.answered())
    return string();
  // The visitor is redirected with a GET: the path of another request may not answer to it
  const string return_path = request.method() == HttpVerb::get ? string(request.target()) : "/";
  return "<link rel=\"stylesheet\" href=\"/consent.css\">"
         "<section class=\"crails-consent\" role=\"dialog\" aria-labelledby=\"crails-consent-title\">"
         "<h2 id=\"crails-consent-title\">" + text("title") + "</h2>"
         "<p>" + text("introduction") + " <a href=\"/consent\">" + text("details") + "</a></p>"
       + form(choice, return_path, false)
       + "</section><script src=\"/consent.js\" defer></script>";
}

string Crails::Consent::settings_page(const HttpRequest& request)
{
  const Registry& registry = Registry::singleton::require();
  const Choice choice(request);
  const string locale = i18n::locale_name();
  string html = "<!DOCTYPE html><html lang=\"" + escape(locale.empty() ? "en" : locale) + "\"><head><meta charset=\"utf-8\">"
                "<meta name=\"viewport\" content=\"width=device-width\">"
                "<title>" + text("title") + "</title></head><body><h1>" + text("title") + "</h1>";

  if (registry.requires_consent())
    html += "<p>" + text("introduction") + "</p>" + form(choice, "/consent", true);
  for (const Category& category : registry.categories())
  {
    html += "<h2>" + text("categories." + category.key + ".title") + "</h2><p>" + text("categories." + category.key + ".description") + "</p><table><tr><th></th><th>"
          + text("provider") + "</th><th>" + text("purpose") + "</th><th>" + text("duration") + "</th></tr>";
    for (const Tracker& tracker : registry.trackers())
    {
      if (tracker.category == category.key)
      {
        const string prefix = "trackers." + tracker.key;

        html += "<tr><td>" + text(prefix + ".name") + "</td><td>" + text(prefix + ".provider") + "</td><td>"
              + text(prefix + ".purpose") + "</td><td>" + text(prefix + ".duration") + "</td></tr>";
      }
    }
    html += "</table>";
  }
  return html + "</body></html>";
}
