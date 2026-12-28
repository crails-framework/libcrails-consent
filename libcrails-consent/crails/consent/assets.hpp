#pragma once
#include <string_view>

namespace Crails::Consent
{
  // Optional: the form works without it, avoids a page reload when nothing changes
  inline constexpr std::string_view script_source = R"js((function () {
  if (window.crailsConsent) return;
  window.crailsConsent = true;

  document.addEventListener("submit", function (event) {
    var form = event.target;
    var button = event.submitter;

    if (!form.classList.contains("crails-consent-form") || !button || !form.closest(".crails-consent"))
      return;
    var data = new URLSearchParams(new FormData(form));
    data.set("decision", button.value);
    var accepts = button.value === "accept" ||
      (button.value === "save" && !!form.querySelector("input[type=checkbox]:checked"));

    event.preventDefault();
    fetch(form.getAttribute("action"), { method: "POST", body: data, credentials: "same-origin", redirect: "manual" })
      .then(function (response) {
        if (response.type !== "opaqueredirect" && !response.ok) throw new Error("consent");
        // Newly allowed scripts are added by the server: the page has to be loaded again
        if (accepts) window.location.reload();
        else form.closest(".crails-consent").remove();
      })
      .catch(function () {
        var input = document.createElement("input");
        input.type = "hidden";
        input.name = "decision";
        input.value = button.value;
        form.appendChild(input);
        form.submit();
      });
  });
})();
)js";

  inline constexpr std::string_view stylesheet_source = R"css(.crails-consent { position: fixed; left: 0; right: 0; bottom: 0; z-index: 1000; max-height: 80vh; overflow: auto;
  padding: 1em; background: Canvas; color: CanvasText; border-top: 1px solid; }
.crails-consent-form button { margin: 0 .5em .5em 0; padding: .5em 1em; }
.crails-consent-form label { display: block; margin: .5em 0; }
)css";
}
