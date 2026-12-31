export { rules } from "./descriptions.mts";
export { suitClass, suitIcons } from "./assets/icons.mts";
import { catalog } from "./cards.mjs";

export const cardFlavor = {
  "Kernel Interrupt": "The scheduler has other plans.",
  Firewall: "Some packets never make it through.",
  "Cron Job": "It runs whether you remember it or not.",
  SSH: "A narrow door into a larger system.",
  "Packet Sniffer": "Traffic tells a story.",
};

export function cardRule(card: { name: string; suit: string }) {
  return catalog[card.name + ":" + card.suit];
}
