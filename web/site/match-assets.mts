import { factionClass, factionTone, factionIconImage, moduleIconImage, serviceIconImage, suitIcons, uiIconImage, tokenIconImage } from "./assets/icons.mts";
import { matchTextParts } from "./board.mts";
import {
  expansionHelp, expansionTurnPlans, factionNotes, managedServiceRules, moduleRules, operators, rules,
  profileAbilities, turnPlans,
} from "./descriptions.mts";
import { cardFlavor, cardRule, suitClass } from "./rules.mts";
import { toggleInfo } from "./turn.mts";
import { wormName } from "./worms.mts";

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
