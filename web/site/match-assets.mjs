import { factionClass, factionTone, factionIconImage, moduleIconImage, serviceIconImage, suitIcons, uiIconImage, tokenIconImage } from "./assets/icons.mjs";
import { matchTextParts } from "./board.mjs";
import {
  expansionHelp, expansionTurnPlans, factionNotes, managedServiceRules, moduleRules, operators, rules,
  profileAbilities, turnPlans,
} from "./descriptions.mjs";
import { cardFlavor, cardRule, suitClass } from "./rules.mjs";
import { toggleInfo } from "./turn.mjs";
import { wormName } from "./worms.mjs";

export const matchAssets = {
  rules: moduleRules,
  factionClass,
  factionImage: factionIconImage,
  moduleImage: moduleIconImage,
  serviceImage: serviceIconImage,
  uiImage: uiIconImage,
  tokenImage: tokenIconImage,
  factionTone,
  boardRules: rules,
  operators,
  ownerName: wormName,
  textParts: matchTextParts,
  toggleInfo,
  suitIcons,
  suitClass,
  cardRule,
  cardFlavor,
  expansionHelp,
  expansionTurnPlans,
  managedServiceRules,
  profileAbilities,
  factionNotes,
  turnPlans,
};
