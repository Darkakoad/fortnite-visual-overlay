import React, { useEffect, useRef, useState } from 'react';
import { BgPatchMessage, NormalizedRect, ScreenMode, VbucksTypography } from '../types/shop';
import { VBucksIcon } from './VBucksIcon';

interface VBucksBadgeProps {
  balance: number;
  shakeNonce: number;
  rect: NormalizedRect;
  typography: VbucksTypography;
  bgPatch: BgPatchMessage | null;
  screenMode?: ScreenMode;
  shopXPct?: number;
  shopYPct?: number;
  shopTextXOffsetPx?: number;
  badgeRef: React.RefObject<HTMLDivElement>;
  textRegionRef: React.RefObject<HTMLDivElement>;
  onStealthAdd2800: () => void;
}

function decodeBase64ToBytes(b64: string): Uint8Array {
  const bin = atob(b64);
  const bytes = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; ++i) {
    bytes[i] = bin.charCodeAt(i);
  }
  return bytes;
}

function toVh(pxAt1080p: number, defaultPx: number, defaultVh: string): string {
  if (Math.abs(pxAt1080p - defaultPx) < 0.01) {
    return defaultVh;
  }
  return `${((pxAt1080p / 1080) * 100).toFixed(4)}vh`;
}

export const VBucksBadge: React.FC<VBucksBadgeProps> = ({
  balance,
  shakeNonce,
  rect,
  typography,
  bgPatch,
  screenMode = 'lobby',
  shopXPct = 91.8,
  shopYPct = 4.25,
  shopTextXOffsetPx = 0,
  badgeRef,
  textRegionRef,
  onStealthAdd2800,
}) => {
  const [displayedBalance, setDisplayedBalance] = useState<number>(balance);
  const [isRolling, setIsRolling] = useState<boolean>(false);
  const [isPulsing, setIsPulsing] = useState<boolean>(false);
  const [isShaking, setIsShaking] = useState<boolean>(false);

  const displayedRef = useRef<number>(balance);
  const prevTargetRef = useRef<number>(balance);
  const rafRef = useRef<number | null>(null);
  const pulseTimerRef = useRef<number | null>(null);
  const patchCanvasRef = useRef<HTMLCanvasElement>(null);

  useEffect(() => {
    if (prevTargetRef.current === balance) {
      return;
    }
    const startVal = displayedRef.current;
    const endVal = balance;
    prevTargetRef.current = balance;

    if (startVal === endVal) {
      return;
    }

    setIsRolling(true);
    setIsPulsing(false);
    if (pulseTimerRef.current !== null) {
      window.clearTimeout(pulseTimerRef.current);
    }
    const pulseStart = requestAnimationFrame(() => {
      setIsPulsing(true);
    });
    pulseTimerRef.current = window.setTimeout(() => {
      setIsPulsing(false);
      pulseTimerRef.current = null;
    }, 820);

    const durationMs = 650;
    const startTime = performance.now();

    const step = (now: number) => {
      const elapsed = now - startTime;
      const progress = Math.min(1, elapsed / durationMs);
      const eased = 1 - Math.pow(1 - progress, 3);
      const nextVal = Math.round(startVal + (endVal - startVal) * eased);
      displayedRef.current = nextVal;
      setDisplayedBalance(nextVal);

      if (progress < 1) {
        rafRef.current = requestAnimationFrame(step);
      } else {
        displayedRef.current = endVal;
        setDisplayedBalance(endVal);
        setIsRolling(false);
        rafRef.current = null;
      }
    };

    if (rafRef.current !== null) {
      cancelAnimationFrame(rafRef.current);
    }
    rafRef.current = requestAnimationFrame(step);

    return () => {
      cancelAnimationFrame(pulseStart);
      if (rafRef.current !== null) {
        cancelAnimationFrame(rafRef.current);
        rafRef.current = null;
      }
    };
  }, [balance]);

  useEffect(() => {
    return () => {
      if (pulseTimerRef.current !== null) {
        window.clearTimeout(pulseTimerRef.current);
      }
    };
  }, []);

  useEffect(() => {
    if (shakeNonce === 0) return;
    setIsShaking(false);
    const raf = requestAnimationFrame(() => setIsShaking(true));
    const t = window.setTimeout(() => setIsShaking(false), 550);
    return () => {
      cancelAnimationFrame(raf);
      window.clearTimeout(t);
    };
  }, [shakeNonce]);

  // Pure vertical column-by-column lerp(C_top(x), C_bot(x), t) with zero blur or horizontal smear
  useEffect(() => {
    const canvas = patchCanvasRef.current;
    if (!canvas || !bgPatch || bgPatch.w <= 0 || bgPatch.h <= 0) return;

    const ctx = canvas.getContext('2d');
    if (!ctx) return;

    let topBytes: Uint8Array;
    let botBytes: Uint8Array;
    try {
      topBytes = decodeBase64ToBytes(bgPatch.top);
      botBytes = decodeBase64ToBytes(bgPatch.bot);
    } catch {
      return;
    }

    const w = bgPatch.w;
    const h = bgPatch.h;
    if (topBytes.length < w * 3 || botBytes.length < w * 3) return;

    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
    }

    const img = ctx.createImageData(w, h);
    const data = img.data;
    const denomY = Math.max(1, h - 1);

    for (let y = 0; y < h; ++y) {
      const t = y / denomY;
      for (let x = 0; x < w; ++x) {
        const si = x * 3;
        const r = Math.round(topBytes[si] + (botBytes[si] - topBytes[si]) * t);
        const g = Math.round(topBytes[si + 1] + (botBytes[si + 1] - topBytes[si + 1]) * t);
        const b = Math.round(topBytes[si + 2] + (botBytes[si + 2] - topBytes[si + 2]) * t);

        const di = (y * w + x) * 4;
        data[di] = r;
        data[di + 1] = g;
        data[di + 2] = b;
        data[di + 3] = 255;
      }
    }

    ctx.putImageData(img, 0, 0);
  }, [bgPatch]);

  const iconVh = toVh(typography.iconDiameterPx, 19.5, '1.81vh');
  const fontVh = toVh(typography.fontSizePx, 16.5, '1.53vh');
  const gapVh = toVh(typography.iconGapPx, 6.0, '0.55vh');
  const coverWidthVh = toVh(typography.coverWidthPx ?? 115.0, 115.0, '10.65vh');

  const handleCoinContextMenu = (e: React.MouseEvent) => {
    e.preventDefault();
    e.stopPropagation();
    onStealthAdd2800();
  };

  const handleCoinDoubleClick = (e: React.MouseEvent) => {
    e.preventDefault();
    e.stopPropagation();
    onStealthAdd2800();
  };

  const isShopScreen = screenMode === 'shop';
  const activeTextXOffset = isShopScreen
    ? shopTextXOffsetPx
    : (typography.textXOffsetPx ?? 0);
  const activeTextYOffset = typography.textYOffsetPx ?? 0;
  const shopRightPct = Number((100 - shopXPct).toFixed(4));

  return (
    <div
      ref={badgeRef}
      data-testid="vbucks-badge"
      data-screen-mode={screenMode}
      style={{
        position: 'fixed',
        ...(isShopScreen
          ? {
              right: `${shopRightPct}%`,
              top: `${shopYPct}%`,
            }
          : {
              left: `${rect.xPct}%`,
              top: `${rect.yPct}%`,
              minWidth: `${rect.wPct}%`,
            }),
        height: `${rect.hPct}%`,
        zIndex: 90,
        background: 'transparent',
      }}
      className="select-none"
    >
      <div
        className={`relative h-full flex items-center ${isShopScreen ? 'justify-end' : 'w-full'} ${
          isPulsing ? 'animate-vbucks-gold' : ''
        } ${isShaking ? 'animate-vbucks-shake' : ''}`}
        style={{
          gap: gapVh,
          background: 'transparent',
          border: 'none',
          boxShadow: 'none',
        }}
      >
        {/* Sharp Column-by-Column Cover Strip Over Full "V-BUCKS" or Shop "[V] 0" */}
        <div
          ref={textRegionRef}
          data-testid="vbucks-text-region"
          aria-hidden="true"
          style={{
            position: 'absolute',
            ...(isShopScreen
              ? {
                  right: 0,
                  width: '100%',
                  minWidth: '7.2vh',
                }
              : {
                  left: '2.04vh',
                  width: coverWidthVh,
                }),
            top: '50%',
            transform: 'translateY(-50%)',
            height: '2.22vh',
            pointerEvents: 'none',
            zIndex: 1,
          }}
        >
          <canvas
            ref={patchCanvasRef}
            data-testid="vbucks-bg-patch"
            style={{
              width: '100%',
              height: '100%',
              display: 'block',
              pointerEvents: 'none',
            }}
          />
        </div>

        {/* Sleek Pure White Circle Icon (1.81vh / 19.5px at 1080p) With Crisp Transparent V Cutout */}
        <div
          data-testid="vbucks-icon-box"
          className="relative z-10 flex items-center justify-center shrink-0"
          style={{
            width: iconVh,
            height: iconVh,
            color: isShaking ? '#ff6b7a' : isRolling ? '#ffe77a' : '#ffffff',
          }}
        >
          <VBucksIcon size="100%" />
          <button
            type="button"
            tabIndex={-1}
            data-testid="vbucks-coin-hotspot"
            aria-label="V-Bucks"
            onDoubleClick={handleCoinDoubleClick}
            onContextMenu={handleCoinContextMenu}
            onMouseDown={(e) => {
              e.preventDefault();
            }}
            style={{
              position: 'absolute',
              inset: '-4px',
              background: 'transparent',
              border: 'none',
              padding: 0,
              margin: 0,
              cursor: 'default',
              outline: 'none',
            }}
          />
        </div>

        {/* FontFace BurbankSmallBlack Digits */}
        <span
          data-testid="vbucks-amount"
          className="vbucks-amount relative z-10 inline-block whitespace-nowrap"
          style={{
            fontFamily: "var(--hud-font, 'BurbankSmallBlack', 'Montserrat', sans-serif)",
            fontSize: fontVh,
            fontWeight: 900,
            letterSpacing: '0.02em',
            lineHeight: 1,
            transform: `translate(${activeTextXOffset}px, ${activeTextYOffset}px)`,
            fontVariantNumeric: 'tabular-nums',
            color: isShaking ? '#ff6b7a' : isRolling ? '#ffe77a' : '#ffffff',
            textShadow: isShaking
              ? '0 0 6px rgba(255, 76, 94, 0.75)'
              : isRolling
                ? '0 0 6px rgba(255, 215, 74, 0.75)'
                : '0 1px 1px rgba(0, 0, 0, 0.2)',
          }}
        >
          {displayedBalance.toLocaleString('en-US')}
        </span>
      </div>
    </div>
  );
};
