(async function () {
  "use strict";

  const noticeUrl = new URL("../portal-notice.json", document.currentScript.src);
  try {
    const response = await fetch(noticeUrl, { cache: "no-store" });
    if (!response.ok) return;
    const notice = await response.json();
    if (notice?.active !== true) return;

    const container = document.getElementById("portal-notice");
    const card = document.getElementById("portal-notice-card");
    const title = document.getElementById("portal-notice-title");
    const message = document.getElementById("portal-notice-message");
    function render() {
      const language = window.MOT_I18N?.language || "de";
      const copy = notice.messages?.[language] || notice.messages?.de;
      card.hidden = typeof copy?.title !== "string" || !copy.title.trim()
        || typeof copy?.message !== "string" || !copy.message.trim();
      container.hidden = card.hidden;
      if (card.hidden) return;
      card.lang = notice.messages?.[language] ? language : "de";
      title.textContent = copy.title;
      if (message) message.textContent = copy.message;
    }

    render();
    window.addEventListener("mot-language-change", render);
  } catch {
    // The optional notice must never interrupt dashboard startup.
  }
})();
