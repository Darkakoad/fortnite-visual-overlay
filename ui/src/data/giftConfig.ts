import {
  ActiveCosmeticItem,
  GiftTheme,
  ItemKind,
  OverlayLayout,
  Rarity,
} from '../types/shop';

export const DEFAULT_OVERLAY_LAYOUT: OverlayLayout = {
  vbucks: { xPct: 55.8, yPct: 4.9, wPct: 7.2, hPct: 2.2 },
  purchaseBtn: { xPct: 5.5, yPct: 61.5, wPct: 18.5, hPct: 6.2 },
  giftBtn: { xPct: 5.5, yPct: 68.8, wPct: 18.5, hPct: 5.4 },
  typography: {
    iconDiameterPx: 19.5,
    fontSizePx: 16.5,
    iconGapPx: 6.0,
    coverWidthPx: 115.0,
    textXOffsetPx: 0.0,
    textYOffsetPx: 0.0,
  },
  shopVbucksXPct: 91.8,
  shopVbucksYPct: 4.25,
  shopTextXOffsetPx: 0.0,
};

export const GIFT_THEMES: GiftTheme[] = [
  {
    id: 'red_gold',
    name: 'Classic Red & Gold',
    boxTop: '#ef3340',
    boxFront: '#c81d2b',
    boxSide: '#96121d',
    ribbon: '#f7c948',
    ribbonHighlight: '#fff0a6',
    glow: 'rgba(247, 201, 72, 0.55)',
  },
  {
    id: 'blue_silver',
    name: 'Blue & Silver',
    boxTop: '#2484e8',
    boxFront: '#155eb2',
    boxSide: '#0e4280',
    ribbon: '#dbe7f3',
    ribbonHighlight: '#ffffff',
    glow: 'rgba(72, 179, 255, 0.55)',
  },
  {
    id: 'purple',
    name: 'Storm Purple',
    boxTop: '#9c4dff',
    boxFront: '#7324d6',
    boxSide: '#4d1399',
    ribbon: '#e7b5ff',
    ribbonHighlight: '#ffffff',
    glow: 'rgba(180, 96, 255, 0.55)',
  },
  {
    id: 'pink',
    name: 'Cuddle Pink',
    boxTop: '#ff5ea8',
    boxFront: '#d92d7c',
    boxSide: '#a01856',
    ribbon: '#ffe2f0',
    ribbonHighlight: '#ffffff',
    glow: 'rgba(255, 110, 185, 0.55)',
  },
];

export const SAMPLE_FRIENDS = [
  'Bugha_FN',
  'Clixx_TTV',
  'SypherPK',
  'NickEh30',
];

function inferKind(rawKind: string, upperName: string): ItemKind {
  const combined = `${rawKind} ${upperName}`.toUpperCase();
  if (combined.includes('BUNDLE')) return 'Bundle';
  if (combined.includes('PICKAXE') || combined.includes('AXE') || combined.includes('BLADE')) {
    return 'Pickaxe';
  }
  if (combined.includes('EMOTE') || combined.includes('GROOVE') || combined.includes('DANCE')) {
    return 'Emote';
  }
  if (combined.includes('GLIDER') || combined.includes('WING')) return 'Glider';
  if (combined.includes('BACK BLING')) return 'Back Bling';
  return 'Outfit';
}

function inferRarity(price: number, kind: ItemKind, upperName: string): Rarity {
  if (upperName.includes('ICON') || upperName.includes('ASTRO') || upperName.includes('SYPHER')) {
    return 'icon';
  }
  if (kind === 'Bundle' || price >= 2000) return 'legendary';
  if (price >= 1500) return 'epic';
  if (price >= 1000) return 'rare';
  if (price === 500 && kind === 'Emote') return 'rare';
  return price <= 800 ? 'uncommon' : 'rare';
}

export function createCosmeticFromOcr(
  rawName: string,
  rawPrice: number,
  rawKind: string,
  usedOcr = true
): ActiveCosmeticItem {
  const cleanName = rawName.trim() || 'FORTNITE ITEM';
  const cleanPrice = Number.isFinite(rawPrice) && rawPrice > 0 ? Math.round(rawPrice) : 1500;
  const upper = cleanName.toUpperCase();
  const kind = inferKind(rawKind, upper);
  const rarity = inferRarity(cleanPrice, kind, upper);

  const palette: Record<Rarity, { accent: string; secondary: string }> = {
    uncommon: { accent: '#67e044', secondary: '#f7c948' },
    rare: { accent: '#36c2ff', secondary: '#a8f1ff' },
    epic: { accent: '#b95eff', secondary: '#48d7ff' },
    legendary: { accent: '#ffaa22', secondary: '#ff5500' },
    icon: { accent: '#28f0e8', secondary: '#ff4dd2' },
  };

  let artVariant = 'drift';
  if (kind === 'Pickaxe') artVariant = upper.includes('STAR') ? 'pickaxe-star' : 'pickaxe-ice';
  else if (kind === 'Emote') artVariant = 'emote';
  else if (kind === 'Glider') artVariant = 'glider';
  else if (kind === 'Bundle') artVariant = 'bundle-phantom';
  else if (upper.includes('KNIGHT')) artVariant = 'knight';
  else if (upper.includes('ONI')) artVariant = 'icon-oni';
  else if (rarity === 'icon') artVariant = 'icon-astro';
  else if (upper.includes('AURA')) artVariant = 'aura';

  return {
    id: `ocr-${cleanName.toLowerCase().replace(/[^a-z0-9]+/g, '-')}-${cleanPrice}`,
    name: cleanName,
    kind,
    rarity,
    price: cleanPrice,
    artVariant,
    accentColor: palette[rarity].accent,
    secondaryColor: palette[rarity].secondary,
    usedOcr,
  };
}
