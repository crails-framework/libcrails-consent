#pragma once
#include "dialog.hpp"
#include <crails/controller/i18n.hpp>
#include <crails/url.hpp>
#include <crails/utils/backtrace.hpp>
#include <optional>
#include <map>

namespace Crails::Consent
{
  template<typename SUPER = Crails::I18nController>
  class CookieConsentController : public SUPER
  {
    // The banner is translated in the locale which I18nController::initialize selects
    static_assert(std::is_base_of_v<Crails::I18nController, SUPER>, "SUPER must inherit Crails::I18nController");
  public:
    CookieConsentController(Crails::Context& context) : SUPER(context) {}

    void initialize() override
    {
      SUPER::initialize();
      if (must_show_consent_banner())
        SUPER::vars["consent_banner"] = Crails::Consent::banner(SUPER::request);
    }

  protected:
    virtual bool must_show_consent_banner() const { return true; }

    std::optional<std::string> read_cookie(const std::string_view category, const std::string& name)
    {
      if (Choice(SUPER::request).allows(category))
      {
        const auto written = written_cookies.find(name);

        if (written == written_cookies.end())
        {
          const auto cookies = request_cookies(SUPER::request);
          const auto sent    = cookies.find(name);

          if (sent != cookies.end())
            return Crails::Url::decode(sent->second);
        }
        else
          return written->second;
      }
      return {};
    }

    void write_cookie(const std::string_view category, const std::string& name, const std::string& value)
    {
      const Registry& registry = Registry::singleton::require();

      if (!registry.is_declared_cookie(name, category))
        throw boost_ext::invalid_argument("Crails::Consent: cookie `" + name + "` is not declared in category `" + std::string(category) + '`');
      if (Choice(SUPER::request).allows(category))
      {
        std::string header = name + '=' + Crails::Url::encode(value) + ";path=/;Max-Age=31536000;SameSite=Lax";

        if (registry.secure_cookie)
          header += ";Secure";
        SUPER::response.add_header(Crails::HttpHeader::set_cookie, header);
        written_cookies[name] = value;
      }
    }

  private:
    std::map<std::string, std::string> written_cookies;
  };
}
