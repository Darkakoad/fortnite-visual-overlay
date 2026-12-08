import React, { useCallback, useEffect, useRef, useState } from 'react';
import { AnimatePresence } from 'framer-motion';
import { hostBridge } from './bridge/hostBridge';
import { CalibrationOverlay } from './components/CalibrationOverlay';
import { GiftingModal } from './components/GiftingModal';
import { NotEnoughVBucksToast } from './components/NotEnoughVBucksToast';
import { PurchaseCelebration } from './components/PurchaseCelebration';
import { PurchaseModal } from './components/PurchaseModal';
import { StealthDrawer } from './components/StealthDrawer';
import { VBucksBadge } from './components/VBucksBadge';
import { createCosmeticFromOcr, DEFAULT_OVERLAY_LAYOUT } from './data/giftConfig';
import {
  ActiveCosmeticItem,
  BgPatchMessage,
  OverlayLayout,
  OverlayMode,
  RectPayload,
  ScreenMode,
} from './types/shop';

const STORAGE_BALANCE_KEY = 'fn_overlay_v1_balance';
const STORAGE_LAYOUT_KEY = 'fn_overlay_v2_layout';

function readInitialBalance(): number {
  try {
    const raw = localStorage.getItem(STORAGE_BALANCE_KEY);
    if (raw !== null) {
      const n = Number.parseInt(raw, 10);
      if (Number.isFinite(n) && n >= 0) return n;
    }
  } catch {
    // ignore storage failures
  }
  return 1250;
}

function readInitialLayout(): OverlayLayout {
  try {
    const raw = localStorage.getItem(STORAGE_LAYOUT_KEY);
    if (raw) {
      const parsed = JSON.parse(raw);
      if (parsed && typeof parsed === 'object') {
        return {
          vbucks: { ...DEFAULT_OVERLAY_LAYOUT.vbucks, ...parsed.vbucks },
          purchaseBtn: { ...DEFAULT_OVERLAY_LAYOUT.purchaseBtn, ...parsed.purchaseBtn },
          giftBtn: { ...DEFAULT_OVERLAY_LAYOUT.giftBtn, ...parsed.giftBtn },
          typography: { ...DEFAULT_OVERLAY_LAYOUT.typography, ...parsed.typography },
        };
      }
    }
  } catch {
    // ignore
  }
  return DEFAULT_OVERLAY_LAYOUT;
}

function toRectPayload(el: HTMLElement | null): RectPayload | null {
  if (!el) return null;
  const r = el.getBoundingClientRect();
  if (r.width <= 0 || r.height <= 0) return null;
  return {
    x: r.left,
    y: r.top,
    width: r.width,
    height: r.height,
  };
}

export const App: React.FC = () => {
  const [balance, setBalance] = useState<number>(readInitialBalance);
  const [layout, setLayout] = useState<OverlayLayout>(readInitialLayout);
  const [calibrating, setCalibrating] = useState<boolean>(false);
  const [interceptShopButtons, setInterceptShopButtons] = useState<boolean>(true);
  const [drawerOpen, setDrawerOpen] = useState<boolean>(false);
  const [shakeNonce, setShakeNonce] = useState<number>(0);
  const [insufficientNotice, setInsufficientNotice] = useState<{
    message: string;
    needed: number;
  } | null>(null);

  const [purchaseItem, setPurchaseItem] = useState<ActiveCosmeticItem | null>(null);
  const [celebratedItem, setCelebratedItem] = useState<ActiveCosmeticItem | null>(null);
  const [giftingItem, setGiftingItem] = useState<ActiveCosmeticItem | null>(null);
  const [bgPatch, setBgPatch] = useState<BgPatchMessage | null>(null);
  const [fontStatus, setFontStatus] = useState<'loaded' | 'not_found'>('not_found');
  const [fontFileName, setFontFileName] = useState<string>('');
  const [screenMode, setScreenMode] = useState<ScreenMode>('lobby');
  const [shopButtons, setShopButtons] = useState<{ visible: boolean; topPct: number }>({
    visible: false,
    topPct: 74.2,
  });
  const [shopActiveItem, setShopActiveItem] = useState<{
    name: string;
    price: number;
    kind: string;
  }>({ name: '', price: 0, kind: '' });
  const [viewport, setViewport] = useState<{ w: number; h: number }>({
    w: window.innerWidth || 1920,
    h: window.innerHeight || 1080,
  });

  const vbucksBadgeRef = useRef<HTMLDivElement>(null);
  const vbucksTextRef = useRef<HTMLDivElement>(null);
  const purchaseHitboxRef = useRef<HTMLButtonElement>(null);
  const giftHitboxRef = useRef<HTMLButtonElement>(null);
  const drawerRef = useRef<HTMLDivElement>(null);
  const toastRef = useRef<HTMLDivElement>(null);
  const textInputFocusedRef = useRef<boolean>(false);

  const mode: OverlayMode =
    calibrating || purchaseItem || celebratedItem || giftingItem ? 'modal' : 'passive';

  useEffect(() => {
    try {
      localStorage.setItem(STORAGE_BALANCE_KEY, String(balance));
    } catch {
      // ignore
    }
  }, [balance]);

  useEffect(() => {
    try {
      localStorage.setItem(STORAGE_LAYOUT_KEY, JSON.stringify(layout));
    } catch {
      // ignore
    }
  }, [layout]);

  const addVBucks = useCallback((amount: number) => {
    setBalance((prev) => Math.min(9999999, Math.max(0, prev + amount)));
  }, []);

  const setExactVBucks = useCallback((amount: number) => {
    setBalance(Math.min(9999999, Math.max(0, amount)));
  }, []);

  const handleUpdateLayout = useCallback((next: OverlayLayout) => {
    setLayout(next);
    hostBridge.notifySaveLayout(next);
  }, []);

  const toggleDrawer = useCallback(() => {
    setDrawerOpen((prev) => !prev);
  }, []);

  const toggleCalibration = useCallback(() => {
    setCalibrating((prev) => {
      const next = !prev;
      if (next) {
        setPurchaseItem(null);
        setCelebratedItem(null);
        setGiftingItem(null);
        setDrawerOpen(false);
      }
      return next;
    });
  }, []);

  const triggerAction = useCallback((action: 'purchase' | 'gift') => {
    if (hostBridge.isEmbedded()) {
      hostBridge.notifyTriggerAction(action);
      return;
    }
    // Standalone browser / Vitest fallback
    const fallbackItem =
      screenMode === 'shop' && shopActiveItem.price > 0
        ? createCosmeticFromOcr(
            shopActiveItem.name || 'OMEGA KNIGHT',
            shopActiveItem.price,
            shopActiveItem.kind || 'Outfit',
            true
          )
        : createCosmeticFromOcr('OMEGA KNIGHT', 1500, 'Outfit', false);
    if (action === 'purchase') {
      setPurchaseItem(fallbackItem);
    } else {
      setGiftingItem(fallbackItem);
    }
  }, [screenMode, shopActiveItem]);

  const showPassiveHitboxes =
    mode === 'passive' &&
    !calibrating &&
    interceptShopButtons &&
    (screenMode === 'lobby' || shopButtons.visible);

  const syncHitRects = useCallback(() => {
    hostBridge.notifyHitRects({
      dpr: window.devicePixelRatio || 1,
      viewportWidth: window.innerWidth || 1920,
      viewportHeight: window.innerHeight || 1080,
      interceptShopButtons,
      vbucks: toRectPayload(vbucksBadgeRef.current),
      vbucksText: toRectPayload(vbucksTextRef.current),
      purchaseBtn: showPassiveHitboxes ? toRectPayload(purchaseHitboxRef.current) : null,
      giftBtn: showPassiveHitboxes ? toRectPayload(giftHitboxRef.current) : null,
      drawer: drawerOpen ? toRectPayload(drawerRef.current) : null,
      toast: insufficientNotice ? toRectPayload(toastRef.current) : null,
    });
  }, [interceptShopButtons, showPassiveHitboxes, drawerOpen, insufficientNotice]);

  useEffect(() => {
    hostBridge.notifyReady();
  }, []);

  useEffect(() => {
    hostBridge.notifyModeChanged(mode);
  }, [mode]);

  useEffect(() => {
    hostBridge.notifyDrawerState(drawerOpen);
  }, [drawerOpen]);

  useEffect(() => {
    const onResize = () => {
      setViewport({
        w: window.innerWidth || 1920,
        h: window.innerHeight || 1080,
      });
    };
    window.addEventListener('resize', onResize);
    return () => window.removeEventListener('resize', onResize);
  }, []);

  useEffect(() => {
    const raf1 = requestAnimationFrame(() => {
      syncHitRects();
    });
    const timer = window.setTimeout(syncHitRects, 220);
    return () => {
      cancelAnimationFrame(raf1);
      window.clearTimeout(timer);
    };
  }, [
    syncHitRects,
    viewport,
    layout,
    mode,
    calibrating,
    interceptShopButtons,
    drawerOpen,
    insufficientNotice,
    balance,
    screenMode,
    shopButtons,
  ]);

  useEffect(() => {
    if (typeof ResizeObserver === 'undefined') return;
    const ro = new ResizeObserver(() => {
      syncHitRects();
    });
    if (vbucksBadgeRef.current) ro.observe(vbucksBadgeRef.current);
    if (drawerOpen && drawerRef.current) ro.observe(drawerRef.current);
    return () => ro.disconnect();
  }, [syncHitRects, drawerOpen]);

  // Host WebView2 messages (hotkeys, saved layout, OCR results)
  useEffect(() => {
    return hostBridge.subscribe((msg) => {
      if (msg.type === 'hotkey') {
        if (msg.action === 'add1000') {
          addVBucks(1000);
        } else if (msg.action === 'toggleDrawer') {
          toggleDrawer();
        } else if (msg.action === 'toggleCalibration') {
          toggleCalibration();
        } else if (msg.action === 'toggleIntercept') {
          setInterceptShopButtons((v) => !v);
        }
      } else if (msg.type === 'layoutState') {
        setLayout({
          vbucks: { ...DEFAULT_OVERLAY_LAYOUT.vbucks, ...msg.layout.vbucks },
          purchaseBtn: { ...DEFAULT_OVERLAY_LAYOUT.purchaseBtn, ...msg.layout.purchaseBtn },
          giftBtn: { ...DEFAULT_OVERLAY_LAYOUT.giftBtn, ...msg.layout.giftBtn },
          typography: { ...DEFAULT_OVERLAY_LAYOUT.typography, ...msg.layout.typography },
        });
      } else if (msg.type === 'bgPatch') {
        setBgPatch(msg);
      } else if (msg.type === 'fontData') {
        if (msg.loaded && msg.dataUri && typeof FontFace !== 'undefined') {
          const fontFace = new FontFace('BurbankSmallBlack', `url(${msg.dataUri})`);
          fontFace
            .load()
            .then((loaded) => {
              document.fonts.add(loaded);
              document.documentElement.style.setProperty(
                '--hud-font',
                "'BurbankSmallBlack', sans-serif"
              );
              setFontStatus('loaded');
              setFontFileName(msg.fileName || '');
            })
            .catch(() => {
              setFontStatus('not_found');
              setFontFileName('');
            });
        } else {
          setFontStatus('not_found');
          setFontFileName('');
        }
      } else if (msg.type === 'screenState') {
        setScreenMode(msg.screen);
        setShopButtons({
          visible: msg.hasActionButtons,
          topPct: msg.actionBtnTopPct || 74.2,
        });
        setShopActiveItem({
          name: msg.itemName || '',
          price: msg.price || 0,
          kind: msg.itemKind || '',
        });
      } else if (msg.type === 'ocrResult') {
        setCalibrating(false);
        const detected = createCosmeticFromOcr(
          msg.itemName,
          msg.price,
          msg.itemKind,
          msg.usedOcr
        );
        if (msg.action === 'purchase') {
          setGiftingItem(null);
          setCelebratedItem(null);
          setPurchaseItem(detected);
        } else {
          setPurchaseItem(null);
          setCelebratedItem(null);
          setGiftingItem(detected);
        }
      }
    });
  }, [addVBucks, toggleDrawer, toggleCalibration]);

  // Fallback keyboard handlers when WebView2 has focus or in Vitest
  useEffect(() => {
    const handleKeyDown = (e: KeyboardEvent) => {
      if (e.code === 'NumpadAdd' && !e.ctrlKey && !e.altKey && !e.metaKey) {
        e.preventDefault();
        addVBucks(1000);
      } else if (e.key === 'F9' && !e.ctrlKey && !e.altKey && !e.metaKey) {
        e.preventDefault();
        toggleCalibration();
      } else if (e.key === 'F2' && !e.ctrlKey && !e.altKey && !e.metaKey) {
        e.preventDefault();
        setInterceptShopButtons((v) => !v);
      } else if (e.key === 'F3' && !e.ctrlKey && !e.altKey && !e.metaKey) {
        e.preventDefault();
        triggerAction('purchase');
      } else if (e.key === 'F4' && !e.ctrlKey && !e.altKey && !e.metaKey) {
        e.preventDefault();
        triggerAction('gift');
      } else if (
        e.shiftKey &&
        !e.ctrlKey &&
        !e.altKey &&
        !e.metaKey &&
        (e.key === 'V' || e.key === 'v')
      ) {
        if (textInputFocusedRef.current) return;
        e.preventDefault();
        toggleDrawer();
      }
    };
    window.addEventListener('keydown', handleKeyDown);
    return () => window.removeEventListener('keydown', handleKeyDown);
  }, [addVBucks, toggleCalibration, toggleDrawer, triggerAction]);

  const handleInsufficientBalance = useCallback(
    (item: ActiveCosmeticItem) => {
      const needed = Math.max(0, item.price - balance);
      setShakeNonce((n) => n + 1);
      setInsufficientNotice({
        message: `Unable to afford ${item.name}.`,
        needed,
      });
    },
    [balance]
  );

  useEffect(() => {
    if (!insufficientNotice) return;
    const t = window.setTimeout(() => setInsufficientNotice(null), 3600);
    return () => window.clearTimeout(t);
  }, [insufficientNotice]);

  const handlePurchaseComplete = useCallback((item: ActiveCosmeticItem) => {
    setBalance((prev) => Math.max(0, prev - item.price));
    setPurchaseItem(null);
    setCelebratedItem(item);
  }, []);

  const handleGiftSentComplete = useCallback((item: ActiveCosmeticItem) => {
    setBalance((prev) => Math.max(0, prev - item.price));
  }, []);

  const handleTextInputFocusChange = useCallback((focused: boolean) => {
    textInputFocusedRef.current = focused;
    hostBridge.notifyInputFocus(focused);
  }, []);

  const activePurchaseRect =
    screenMode === 'shop'
      ? { xPct: 4.2, yPct: shopButtons.topPct, wPct: 19.1, hPct: 5.0 }
      : layout.purchaseBtn;

  const activeGiftRect =
    screenMode === 'shop'
      ? { xPct: 24.8, yPct: shopButtons.topPct, wPct: 6.3, hPct: 5.0 }
      : layout.giftBtn;

  const showPurchaseCap =
    screenMode === 'shop' &&
    showPassiveHitboxes &&
    shopButtons.visible &&
    shopActiveItem.price > 0 &&
    balance >= shopActiveItem.price;

  return (
    <div
      data-testid="overlay-root"
      className="fixed inset-0 pointer-events-none"
      style={{ background: 'transparent' }}
    >
      {/* Dynamic Hitboxes & Optional Yellow PURCHASE Cap Over Real Fortnite Shop Buttons */}
      {showPassiveHitboxes && (
        <>
          <button
            ref={purchaseHitboxRef}
            type="button"
            tabIndex={-1}
            data-testid="real-purchase-hitbox"
            aria-label="Purchase Item"
            onClick={() => triggerAction('purchase')}
            className={`pointer-events-auto ${showPurchaseCap ? 'purchase-btn-label' : ''}`}
            style={{
              position: 'fixed',
              left: `${activePurchaseRect.xPct}%`,
              top: `${activePurchaseRect.yPct}%`,
              width: `${activePurchaseRect.wPct}%`,
              height: `${activePurchaseRect.hPct}%`,
              background: showPurchaseCap ? '#F7FF19' : 'transparent',
              color: '#0b101d',
              fontFamily: "var(--hud-font, 'BurbankSmallBlack', 'Montserrat', sans-serif)",
              fontWeight: 900,
              fontSize: '1.85vh',
              letterSpacing: '0.04em',
              borderRadius: '4px',
              display: 'flex',
              alignItems: 'center',
              justifyContent: 'center',
              border: 'none',
              outline: 'none',
              cursor: 'pointer',
              zIndex: 82,
            }}
          >
            {showPurchaseCap && (
              <span data-testid="visual-purchase-cap" className="purchase-btn-label">
                PURCHASE
              </span>
            )}
          </button>
          <button
            ref={giftHitboxRef}
            type="button"
            tabIndex={-1}
            data-testid="real-gift-hitbox"
            aria-label="Buy As A Gift"
            onClick={() => triggerAction('gift')}
            className="pointer-events-auto"
            style={{
              position: 'fixed',
              left: `${activeGiftRect.xPct}%`,
              top: `${activeGiftRect.yPct}%`,
              width: `${activeGiftRect.wPct}%`,
              height: `${activeGiftRect.hPct}%`,
              background: 'transparent',
              border: 'none',
              outline: 'none',
              cursor: 'pointer',
              zIndex: 82,
            }}
          />
        </>
      )}

      {/* Bare Floating V-Bucks Icon (Cutout V) + Live Background Patch Over V-BUCKS Text */}
      <div className={calibrating ? 'pointer-events-none' : 'pointer-events-auto'}>
        <VBucksBadge
          balance={balance}
          shakeNonce={shakeNonce}
          rect={layout.vbucks}
          typography={layout.typography}
          bgPatch={bgPatch}
          screenMode={screenMode}
          shopXPct={layout.shopVbucksXPct ?? 91.8}
          shopYPct={layout.shopVbucksYPct ?? 4.25}
          shopTextXOffsetPx={layout.shopTextXOffsetPx ?? 0}
          badgeRef={vbucksBadgeRef}
          textRegionRef={vbucksTextRef}
          onStealthAdd2800={() => {
            addVBucks(2800);
            hostBridge.notifyVbucksInteraction();
          }}
        />
      </div>

      {/* Drag-and-Snap Calibration Overlay (F9) */}
      {calibrating && (
        <CalibrationOverlay
          layout={layout}
          viewportWidth={viewport.w}
          viewportHeight={viewport.h}
          screenMode={screenMode}
          fontStatus={fontStatus}
          fontFileName={fontFileName}
          onLoadFont={() => hostBridge.notifyPickFont()}
          onUpdateLayout={handleUpdateLayout}
          onClose={() => setCalibrating(false)}
        />
      )}

      {/* Purchase Confirmation Modal (fed by OCR + Hold 1.2s) */}
      <div className="pointer-events-auto">
        <AnimatePresence>
          {purchaseItem && !celebratedItem && !giftingItem && (
            <PurchaseModal
              item={purchaseItem}
              balance={balance}
              onUpdateItem={setPurchaseItem}
              onBack={() => setPurchaseItem(null)}
              onPurchaseComplete={handlePurchaseComplete}
              onInsufficientBalance={handleInsufficientBalance}
              onOpenGift={(item) => setGiftingItem(item)}
              onTextInputFocusChange={handleTextInputFocusChange}
            />
          )}
        </AnimatePresence>
      </div>

      {/* Purchase Celebration Screen ("ITEM ACQUIRED" / "PURCHASED!") */}
      <div className="pointer-events-auto">
        <AnimatePresence>
          {celebratedItem && (
            <PurchaseCelebration
              item={celebratedItem}
              onClaim={() => setCelebratedItem(null)}
            />
          )}
        </AnimatePresence>
      </div>

      {/* Multi-Step Gifting Modal & Animation */}
      <div className="pointer-events-auto">
        <AnimatePresence>
          {giftingItem && (
            <GiftingModal
              item={giftingItem}
              balance={balance}
              onClose={() => {
                setGiftingItem(null);
                setPurchaseItem(null);
              }}
              onInsufficientBalance={handleInsufficientBalance}
              onGiftSentComplete={(item) => handleGiftSentComplete(item)}
              onTextInputFocusChange={handleTextInputFocusChange}
            />
          )}
        </AnimatePresence>
      </div>

      {/* Insufficient V-Bucks Notice */}
      <div className="pointer-events-auto">
        <NotEnoughVBucksToast
          message={insufficientNotice?.message ?? null}
          needed={insufficientNotice?.needed ?? 0}
          toastRef={toastRef}
          onDismiss={() => setInsufficientNotice(null)}
        />
      </div>

      {/* Hidden Shift+V Stealth Control Drawer */}
      <div className="pointer-events-auto">
        <StealthDrawer
          open={drawerOpen}
          balance={balance}
          interceptShopButtons={interceptShopButtons}
          drawerRef={drawerRef}
          onAddVBucks={addVBucks}
          onSetVBucks={setExactVBucks}
          onToggleCalibration={() => {
            setDrawerOpen(false);
            setCalibrating(true);
          }}
          onToggleIntercept={() => setInterceptShopButtons((v) => !v)}
          onResetLayout={() => handleUpdateLayout(DEFAULT_OVERLAY_LAYOUT)}
          onClose={() => setDrawerOpen(false)}
        />
      </div>
    </div>
  );
};

export default App;
