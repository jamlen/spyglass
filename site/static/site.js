// The video comes from YouTube only once you press play.
for (const link of document.querySelectorAll("a[data-video]"))
  link.addEventListener("click", (event) => {
    if (event.ctrlKey || event.metaKey || event.shiftKey) return;
    event.preventDefault();
    const frame = document.createElement("iframe");
    frame.src = `https://www.youtube-nocookie.com/embed/${link.dataset.video}?autoplay=1&rel=0`;
    frame.title = "Spyglass video";
    frame.allow = "autoplay; encrypted-media; picture-in-picture; fullscreen";
    // YouTube refuses to play without knowing the page's site.
    frame.referrerPolicy = "strict-origin-when-cross-origin";
    link.replaceWith(frame);
    frame.focus();
  });

// Puts the visitor's own system first on the download page.
const list = document.querySelector(".downloads");
if (list) {
  const agent = navigator.userAgent;
  // A phone or tablet says Linux or Mac too, but can't run Spyglass. An iPad says it's a Mac, with a touch screen.
  const mobile = /Android|iPhone|iPad|Mobile/.test(agent) || (/Macintosh/.test(agent) && navigator.maxTouchPoints > 1);
  const system = mobile ? "" : /Windows/.test(agent) ? "windows" : /Macintosh/.test(agent) ? "mac" : /Linux/.test(agent) ? "linux" : "";
  const own = system && list.querySelector(`[data-system="${system}"]`);
  if (own) {
    own.classList.add("own");
    list.prepend(own);
  }
  if (mobile) document.querySelector(".on-phone").hidden = false;
}

for (const pre of document.querySelectorAll("pre")) {
  const button = document.createElement("button");
  button.type = "button";
  button.textContent = "Copy";
  button.addEventListener("click", async () => {
    try {
      await navigator.clipboard.writeText(pre.querySelector("code").textContent);
      button.textContent = "Copied";
    } catch {
      button.textContent = "Select it to copy";
    }
    setTimeout(() => (button.textContent = "Copy"), 2000);
  });
  const box = document.createElement("div");
  box.className = "copy";
  pre.replaceWith(box);
  box.append(pre, button);
}
