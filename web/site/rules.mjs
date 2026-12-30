export { rules } from "./descriptions.mjs";
export { suitClass, suitIcons } from "./assets/icons.mjs";
import { catalog } from "./cards.mjs";

export const cardFlavor = {
  "Kernel Interrupt": "The scheduler has other plans.",
  Firewall: "Some packets never make it through.",
  "Cron Job": "It runs whether you remember it or not.",
  SSH: "A narrow door into a larger system.",
  "Packet Sniffer": "Traffic tells a story.",
};

export function cardRule(card) {
  return catalog[card.name + ":" + card.suit];
}
