export function toggleInfo(trigger: HTMLElement, popup: HTMLElement) {
  if (popup.matches(":popover-open")) {
    popup.hidePopover();
    return;
  }
  popup.style.removeProperty("--popup-top");
  popup.style.removeProperty("--popup-max-height");
  (popup as HTMLElement & { showPopover(options: { source: HTMLElement }): void }).showPopover({ source: trigger });
  const anchor = trigger.getBoundingClientRect();
  const { width, height } = popup.getBoundingClientRect();
  const row = trigger.closest("[data-info-anchor]")?.getBoundingClientRect();
  if (row) {
    const gap = 8;
    const inset = 12;
    const spaceBelow = innerHeight - row.bottom - gap - inset;
    const spaceAbove = row.top - gap - inset;
    const below = spaceBelow >= height || spaceBelow >= spaceAbove;
    const available = Math.max(0, below ? spaceBelow : spaceAbove);
    const top = below ? row.bottom + gap : row.top - gap - Math.min(height, available);
    popup.style.left = Math.max(inset, Math.min(row.left, innerWidth - width - inset)) + "px";
    popup.style.setProperty("--popup-top", top + "px");
    popup.style.setProperty("--popup-max-height", available + "px");
    return;
  }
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
