#pragma once
#include "choice.hpp"

namespace Crails::Consent
{
  // The banner: empty if nothing needs consent, or if the visitor already answered
  std::string banner(const HttpRequest&);
  // Lets the visitor change their answer: link to /consent from every page
  std::string settings_page(const HttpRequest&);
}
