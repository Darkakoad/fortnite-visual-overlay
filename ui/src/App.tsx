import React, { useCallback, useEffect, useRef, useState } from 'react';
import { AnimatePresence } from 'framer-motion';
import { hostBridge } from './bridge/hostBridge';
import { GiftingModal } from './components/GiftingModal';
import { ItemInspectionModal } from './components/ItemInspectionModal';
import { NotEnoughVBucksToast } from './components/NotEnoughVBucksToast';
import { PurchaseCelebration } from './components/PurchaseCelebration';
import { ShopView } from './components/ShopView';
import { StealthDrawer } from './components/StealthDrawer';
import { VBucksBadge } from './components/VBucksBadge';
import { DEFAULT_HUD_ALIGNMENT } from './data/shopItems';
import { HudAlignment, OverlayMode, RectPayload, ShopItem } from './types/shop';

const STORAGE_BALANCE_KEY = 'fn_overlay_v1_balance';
const STORAGE_OWNED_KEY = 'fn_overlay_v1_owned';
const STORAGE_ALIGN_KEY = 'fn_overlay_v1_align';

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

function readInitialOwned(): Set<string> {
  try {
    const raw = localStorage.getItem(STORAGE_OWNED_KEY);
    if (raw) {
      const arr = JSON.parse(raw);
      if (Array.isArray(arr)) {
        return new Set(arr.filter((x): x is string => typeof x === 'string'));
      }
    }
  } catch {
    // ignore storage failures
  }
  return new Set<string>();
}

function readInitialAlignment(): HudAlignment {
  try {
    const raw = localStorage.getItem(STORAGE_ALIGN_KEY);
    if (raw) {
      const parsed = JSON.parse(raw);
      if (parsed && typeof parsed === 'object') {
        return { ...DEFAULT_HUD_ALIGNMENT, ...parsed };
      }
    }
  } catch {
    // ignore
  }
  return DEFAULT_HUD_ALIGNMENT;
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
  const [mode, setMode] = useState<OverlayMode>('play');
  const [balance, setBalance] = useState<number>(readInitialBalance);
  const [ownedIds, setOwnedIds] = useState<Set<string>>(readInitialOwned);
  const [alignment, setAlignment] = useState<HudAlignment>(readInitialAlignment);
  const [drawerOpen, setDrawerOpen] = useState<boolean>(false);
  const [shakeNonce, setShakeNonce] = useState<number>(0);
  const [insufficientNotice, setInsufficientNotice] = useState<{
    message: string;
    needed: number;
  } | null>(null);

  const [inspectedItem, setInspectedItem] = useState<ShopItem | null>(null);
  const [celebratedItem, setCelebratedItem] = useState<ShopItem | null>(null);
  const [giftingItem, setGiftingItem] = useState<ShopItem | null>(null);
  const [viewport, setViewport] = useState<{ w: number; h: number }>({
    w: window.innerWidth || 1920,
    h: window.innerHeight || 1080,
  });

  const vbucksBadgeRef = useRef<HTMLDivElement>(null);
  const shopTriggerRef = useRef<HTMLButtonElement>(null);
  const drawerRef = useRef<HTMLDivElement>(null);
  const toastRef = useRef<HTMLDivElement>(null);
  const textInputFocusedRef = useRef<boolean>(false);

  const hudScale = Math.max(0.65, Math.min(2.0, viewport.h / 1080));
  const effectiveScale = Math.max(0.65, Math.min(2.2, hudScale * alignment.hudScale));

  // Persist state locally
  useEffect(() => {
    try {
      localStorage.setItem(STORAGE_BALANCE_KEY, String(balance));
    } catch {
      // ignore
    }
  }, [balance]);

  useEffect(() => {
    try {
      localStorage.setItem(STORAGE_OWNED_KEY, JSON.stringify(Array.from(ownedIds)));
    } catch {
      // ignore
    }
  }, [ownedIds]);

  useEffect(() => {
    try {
      localStorage.setItem(STORAGE_ALIGN_KEY, JSON.stringify(alignment));
    } catch {
      // ignore
    }
  }, [alignment]);

  const addVBucks = useCallback((amount: number) => {
    setBalance((prev) => Math.min(9999999, Math.max(0, prev + amount)));
  }, []);

  const setExactVBucks = useCallback((amount: number) => {
    setBalance(Math.min(9999999, Math.max(0, amount)));
  }, []);

  const switchMode = useCallback((next: OverlayMode) => {
    setMode(next);
  }, []);

  const toggleShop = useCallback(() => {
    setMode((prev) => (prev === 'play' ? 'shop' : 'play'));
  }, []);

  const toggleDrawer = useCallback(() => {
    setDrawerOpen((prev) => !prev);
  }, []);

  const syncHitRects = useCallback(() => {
    hostBridge.notifyHitRects({
      dpr: window.devicePixelRatio || 1,
      viewportWidth: window.innerWidth || 1920,
      viewportHeight: window.innerHeight || 1080,
      vbucks: toRectPayload(vbucksBadgeRef.current),
      shopTab: mode === 'play' ? toRectPayload(shopTriggerRef.current) : null,
      drawer: drawerOpen ? toRectPayload(drawerRef.current) : null,
      toast: insufficientNotice ? toRectPayload(toastRef.current) : null,
    });
  }, [mode, drawerOpen, insufficientNotice]);

  // Initial mount notification
  useEffect(() => {
    hostBridge.notifyReady();
  }, []);

  // Sync mode changes cleanly outside React state updaters
  useEffect(() => {
    if (mode === 'play') {
      setInspectedItem(null);
      setCelebratedItem(null);
      setGiftingItem(null);
      setInsufficientNotice(null);
    }
    hostBridge.notifyModeChanged(mode);
  }, [mode]);

  // Sync drawer state cleanly outside React state updaters
  useEffect(() => {
    hostBridge.notifyDrawerState(drawerOpen);
  }, [drawerOpen]);

  // Keep viewport tracked & push hit rects cleanly after layout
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
  }, [syncHitRects, viewport, alignment, mode, drawerOpen, insufficientNotice, balance]);

  useEffect(() => {
    if (typeof ResizeObserver === 'undefined') return;
    const ro = new ResizeObserver(() => {
      syncHitRects();
    });
    if (vbucksBadgeRef.current) ro.observe(vbucksBadgeRef.current);
    if (drawerOpen && drawerRef.current) ro.observe(drawerRef.current);
    return () => ro.disconnect();
  }, [syncHitRects, drawerOpen]);

  // Host WebView2 messages (NumPad+, Shift+V, F2)
  useEffect(() => {
    return hostBridge.subscribe((msg) => {
      if (msg.type === 'hotkey') {
        if (msg.action === 'add1000') {
          addVBucks(1000);
        } else if (msg.action === 'toggleDrawer') {
          toggleDrawer();
        } else if (msg.action === 'toggleShop') {
          toggleShop();
        }
      }
    });
  }, [addVBucks, toggleDrawer, toggleShop]);

  // Fallback local keyboard handlers when WebView2 itself has focus or running in browser test
  useEffect(() => {
    const handleKeyDown = (e: KeyboardEvent) => {
      if (e.code === 'NumpadAdd' && !e.ctrlKey && !e.altKey && !e.metaKey) {
        e.preventDefault();
        addVBucks(1000);
      } else if (e.key === 'F2' && !e.ctrlKey && !e.altKey && !e.metaKey) {
        e.preventDefault();
        toggleShop();
      } else if (e.shiftKey && !e.ctrlKey && !e.altKey && !e.metaKey && (e.key === 'V' || e.key === 'v')) {
        if (textInputFocusedRef.current) return;
        e.preventDefault();
        toggleDrawer();
      }
    };
    window.addEventListener('keydown', handleKeyDown);
    return () => window.removeEventListener('keydown', handleKeyDown);
  }, [addVBucks, toggleDrawer, toggleShop]);

  const handleInsufficientBalance = useCallback(
    (item: ShopItem) => {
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

  const handlePurchaseComplete = useCallback((item: ShopItem) => {
    setBalance((prev) => Math.max(0, prev - item.price));
    setOwnedIds((prev) => {
      const next = new Set(prev);
      next.add(item.id);
      return next;
    });
    setInspectedItem(null);
    setCelebratedItem(item);
  }, []);

  const handleGiftSentComplete = useCallback((item: ShopItem) => {
    setBalance((prev) => Math.max(0, prev - item.price));
  }, []);

  const handleResetOwned = useCallback(() => {
    setOwnedIds(new Set<string>());
  }, []);

  const handleTextInputFocusChange = useCallback((focused: boolean) => {
    textInputFocusedRef.current = focused;
    hostBridge.notifyInputFocus(focused);
  }, []);

  return (
    <div
      data-testid="overlay-root"
      className="fixed inset-0 pointer-events-none"
      style={{ background: 'transparent' }}
    >
      {/* In PLAY mode: invisible clickable trigger over Fortnite's real top navigation SHOP tab */}
      {mode === 'play' && (
        <button
          ref={shopTriggerRef}
          type="button"
          tabIndex={-1}
          data-testid="lobby-shop-trigger"
          aria-label="Open Fortnite Item Shop"
          onClick={() => switchMode('shop')}
          className="pointer-events-auto"
          style={{
            position: 'fixed',
            top: `${Math.round(18 * effectiveScale + alignment.shopTabOffsetY)}px`,
            left: `${Math.round(316 * effectiveScale + alignment.shopTabOffsetX)}px`,
            width: `${Math.round(86 * effectiveScale)}px`,
            height: `${Math.round(42 * effectiveScale)}px`,
            background: 'transparent',
            border: 'none',
            outline: 'none',
            cursor: 'pointer',
            zIndex: 85,
          }}
        />
      )}

      {/* Persistent Top-Right 1:1 V-Bucks Pill (Always Visible in Play & Shop) */}
      <div className="pointer-events-auto">
        <VBucksBadge
          balance={balance}
          shakeNonce={shakeNonce}
          hudScale={hudScale}
          alignment={alignment}
          badgeRef={vbucksBadgeRef}
          onStealthAdd2800={() => {
            addVBucks(2800);
            hostBridge.notifyVbucksInteraction();
          }}
        />
      </div>

      {/* Full 1:1 Fortnite Item Shop Inside Game */}
      <div className={mode === 'shop' ? 'pointer-events-auto' : 'pointer-events-none'}>
        <AnimatePresence>
          {mode === 'shop' && (
            <ShopView
              ownedIds={ownedIds}
              hudScale={hudScale}
              alignment={alignment}
              onSelectPlay={() => switchMode('play')}
              onSelectItem={(item) => setInspectedItem(item)}
            />
          )}
        </AnimatePresence>
      </div>

      {/* Item Inspection Modal */}
      <div className="pointer-events-auto">
        <AnimatePresence>
          {mode === 'shop' && inspectedItem && !celebratedItem && !giftingItem && (
            <ItemInspectionModal
              item={inspectedItem}
              balance={balance}
              isOwned={ownedIds.has(inspectedItem.id)}
              onBack={() => setInspectedItem(null)}
              onPurchaseComplete={handlePurchaseComplete}
              onInsufficientBalance={handleInsufficientBalance}
              onOpenGift={(item) => setGiftingItem(item)}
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
                setInspectedItem(null);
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
          ownedCount={ownedIds.size}
          alignment={alignment}
          drawerRef={drawerRef}
          onAddVBucks={addVBucks}
          onSetVBucks={setExactVBucks}
          onResetOwned={handleResetOwned}
          onUpdateAlignment={setAlignment}
          onClose={() => {
            setDrawerOpen(false);
          }}
        />
      </div>
    </div>
  );
};

export default App;
