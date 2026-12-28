# libcrails-consent

Tools to declare a site's trackers and to ask for consent. It does not make a site
compliant by itself: what you declare, and in which category, is your decision.

## Declare, when the application starts

The registry is a singleton. Its argument is the version of what you ask visitors to accept.

```cpp
SingletonInstantiator<Crails::Consent::Registry> consent("1");

consent->declare_category({"preferences"});
consent->declare({"theme", "preferences", {"theme"}});
Crails::Consent::mount(router); // requires the form request parser
```

The instance must live as long as the server. **Change the version** when you add a tracker,
or change what one does or who receives the data: visitors who already answered are not asked
again otherwise, and a tracker added to a category they accepted is allowed at once.

`necessary` already exists: its trackers are exempt and never asked about.

## Translate

Every text of the dialog is an `i18n::t` key under `consent.`, in the locale which
`libcrails-i18n` selected for the request. The package provides `locales/en.json`, `fr.json`
and `es.json` for the dialog, the `necessary` category and its two trackers. Copy those you
need into your application (as `locales/consent.en.json`, for instance) and load them:

```c++
t.add_locale("en", "locales/consent.en.json");
t.add_locale("en", "locales/en.json"); // loaded last: may override the above
```

The texts of what you declare go in your own files:

```json
{"consent": {
  "categories": {"preferences": {"title": "Preferences", "description": "Remembers how you like the site."}},
  "trackers": {"theme": {"name": "Theme", "provider": "This site", "purpose": "Remembers the theme", "duration": "1 year"}}
}}
```

A missing translation shows as its key.

## Show the banner

Inherit `CookieConsentController` instead of `RenderController`
(or give it your own base: `CookieConsentController<MyController>`):

```cpp
#include <crails/consent/cookie_consent_controller.hpp>

class PageController : public Crails::Consent::CookieConsentController<ApplicationController>
{
public:
  PageController(Crails::Context& context) : CookieConsentController(context) {}

protected:
  bool must_show_consent_banner() const override { return get_action_name() != "embed"; }
};
```

Then print it in your `libcrails-html-views` layout. `<%= %>` does not escape it:

```
std::string @consent_banner = "";
// END LINKING
<%= consent_banner %>
```

Also link to `/consent` from every page, so that visitors can change their mind.

## Store data in cookies, once allowed

In a `CookieConsentController`, use `write_cookie` and `read_cookie`:

```cpp
write_cookie("preferences", "theme", theme);

const std::optional<std::string> theme = read_cookie("preferences", "theme");
```

Both do nothing unless the visitor allows the category. The registry must declare the cookie
under that category, so that it gets removed on refusal: `write_cookie` throws otherwise.
Cookies last a year, and are `Secure` unless `secure_cookie` is false.

Do not keep such data in `session`: its cookie counts as necessary, so refusing would not remove it.

- Anything not allowed must not be emitted at all: nothing blocks it for you.
- A page which depends on the choice must not be served from a shared cache.
- Set `secure_cookie = false` to test over plain HTTP.
- `on_choice` receives each choice, if you have to keep a proof of consent.

## Check

`Crails::Consent::undeclared_cookies(response)` lists the cookies missing from the
registry. It does not see cookies set by scripts, nor requests to third parties.
