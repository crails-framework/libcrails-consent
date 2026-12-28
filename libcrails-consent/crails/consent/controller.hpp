#pragma once
#include "dialog.hpp"
#include <crails/controller/i18n.hpp>
#include <crails/router.hpp>
#include <set>

namespace Crails::Consent
{
  class Registry;

  class Controller : public Crails::I18nController
  {
  public:
    Controller(Crails::Context& context) : Crails::I18nController(context) {}

    void show();
    void update();
    void script();
    void stylesheet();

  protected:
    bool must_protect_from_forgery() const override { return false; }

  private:
    bool is_same_origin() const;
    void send_text(const std::string_view type, const std::string_view body);
    std::set<std::string> accepted_categories(const Registry&, const std::string&);
  };

  void mount(Crails::Router&);
}
