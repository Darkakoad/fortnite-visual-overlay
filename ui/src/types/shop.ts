export type Rarity = 'uncommon' | 'rare' | 'epic' | 'legendary' | 'icon';

export type ItemKind =
  | 'Outfit'
  | 'Pickaxe'
  | 'Emote'
  | 'Glider'
  | 'Back Bling'
  | 'Bundle';

export type OverlayMode = 'passive' | 'modal';

export type ScreenMode = 'lobby' | 'shop';

export type GiftThemeId = 'red_gold' | 'blue_silver' | 'purple' | 'pink';

export type CalibrationTargetKey = 'vbucks' | 'purchaseBtn' | 'giftBtn';

export interface NormalizedRect {
  xPct: number;
  yPct: number;
  wPct: number;
  hPct: number;
}

export interface VbucksTypography {
  iconDiameterPx: number;
  fontSizePx: number;
  iconGapPx: number;
  coverWidthPx: number;
  textXOffsetPx: number;
  textYOffsetPx: number;
}

export interface OverlayLayout {
  vbucks: NormalizedRect;
  purchaseBtn: NormalizedRect;
  giftBtn: NormalizedRect;
  typography: VbucksTypography;
  shopVbucksXPct?: number;
  shopVbucksYPct?: number;
  shopTextXOffsetPx?: number;
}

export interface ActiveCosmeticItem {
  id: string;
  name: string;
  kind: ItemKind;
  rarity: Rarity;
  price: number;
  artVariant: string;
  accentColor: string;
  secondaryColor: string;
  usedOcr?: boolean;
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
  interceptShopButtons: boolean;
  vbucks: RectPayload | null;
  vbucksText: RectPayload | null;
  purchaseBtn: RectPayload | null;
  giftBtn: RectPayload | null;
  drawer: RectPayload | null;
  toast: RectPayload | null;
}

export interface BgPatchMessage {
  type: 'bgPatch';
  w: number;
  h: number;
  top: string;
  bot: string;
}

export type HostIncomingMessage =
  | {
      type: 'hotkey';
      action:
        | 'add1000'
        | 'toggleDrawer'
        | 'toggleCalibration'
        | 'toggleIntercept';
    }
  | {
      type: 'hostState';
      targetWidth: number;
      targetHeight: number;
      dpi: number;
      foreground: boolean;
      demoMode: boolean;
    }
  | {
      type: 'layoutState';
      layout: OverlayLayout;
    }
  | BgPatchMessage
  | {
      type: 'fontData';
      loaded: boolean;
      fileName: string;
      dataUri: string;
    }
  | {
      type: 'screenState';
      screen: ScreenMode;
      hasActionButtons: boolean;
      actionBtnTopPct: number;
      itemName: string;
      price: number;
      itemKind: string;
    }
  | {
      type: 'ocrResult';
      action: 'purchase' | 'gift';
      itemName: string;
      price: number;
      itemKind: string;
      usedOcr: boolean;
    };
