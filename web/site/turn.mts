export function toggleInfo(trigger: HTMLElement, popup: HTMLElement) {
  if (popup.matches(":popover-open")) {
    popup.hidePopover();
    return;
  }
  popup.style.removeProperty("--popup-top");
  (popup as HTMLElement & { showPopover(options: { source: HTMLElement }): void }).showPopover({ source: trigger });
  const anchor = trigger.getBoundingClientRect();
  const { width, height } = popup.getBoundingClientRect();
  const rail = trigger.closest(".map-dock")?.getBoundingClientRect();
  const left =
    rail && rail.left >= width + 20
      ? rail.left - width - 8
      : anchor.left >= width + 20
        ? anchor.left - width - 8
        : anchor.right + 8;
  popup.style.left =
    Math.max(12, Math.min(left, innerWidth - width - 12)) + "px";
  popup.style.setProperty(
    "--popup-top",
    Math.max(12, Math.min(anchor.top, innerHeight - height - 12)) + "px",
  );
}
