export type Rarity = 'uncommon' | 'rare' | 'epic' | 'legendary' | 'icon';

export type ShopCategory = 'Featured' | 'Daily' | 'Icon Series' | 'Bundles';

export type ItemKind = 'Outfit' | 'Pickaxe' | 'Emote' | 'Glider' | 'Back Bling' | 'Bundle';

export type OverlayMode = 'play' | 'shop';

export type GiftThemeId = 'red_gold' | 'blue_silver' | 'purple' | 'pink';

export interface ShopItem {
  id: string;
  name: string;
  kind: ItemKind;
  rarity: Rarity;
  category: ShopCategory;
  price: number;
  description: string;
  setLabel?: string;
  artVariant: string;
  accentColor: string;
  secondaryColor: string;
  bundleIncludes?: string[];
  featuredWide?: boolean;
}

export interface GiftTheme {
  id: GiftThemeId;
  name: string;
  boxTop: string;
  boxFront: string;
  boxSide: string;
  ribbon: string;
  ribbonHighlight: string;
  glow: string;
}

export interface HudAlignment {
  vbucksOffsetX: number;
  vbucksOffsetY: number;
  shopTabOffsetX: number;
  shopTabOffsetY: number;
  hudScale: number;
}

export interface RectPayload {
  x: number;
  y: number;
  width: number;
  height: number;
}

export interface HitRectsMessage {
  type: 'hitRects';
  dpr: number;
  viewportWidth: number;
  viewportHeight: number;
  vbucks: RectPayload | null;
  shopTab: RectPayload | null;
  drawer: RectPayload | null;
  toast: RectPayload | null;
}

export type HostIncomingMessage =
  | {
      type: 'hotkey';
      action: 'add1000' | 'toggleDrawer' | 'toggleShop';
    }
  | {
      type: 'hostState';
      targetWidth: number;
      targetHeight: number;
      dpi: number;
      foreground: boolean;
      demoMode: boolean;
    };
