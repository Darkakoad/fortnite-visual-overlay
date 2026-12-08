import React, { useEffect, useRef, useState } from 'react';
import { BgPatchMessage, NormalizedRect, VbucksTypography } from '../types/shop';
import { VBucksIcon } from './VBucksIcon';

interface VBucksBadgeProps {
  balance: number;
  shakeNonce: number;
  rect: NormalizedRect;
  typography: VbucksTypography;
  bgPatch: BgPatchMessage | null;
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

  // 4-border Coons bilinear interpolation over the tight V-BUCKS text patch with 2px soft alpha feather
  useEffect(() => {
    const canvas = patchCanvasRef.current;
    if (!canvas || !bgPatch || bgPatch.w <= 0 || bgPatch.h <= 0) return;

    const ctx = canvas.getContext('2d');
    if (!ctx) return;

    let topBytes: Uint8Array;
    let botBytes: Uint8Array;
    let leftBytes: Uint8Array | null = null;
    let rightBytes: Uint8Array | null = null;
    try {
      topBytes = decodeBase64ToBytes(bgPatch.top);
      botBytes = decodeBase64ToBytes(bgPatch.bot);
      if (bgPatch.left) leftBytes = decodeBase64ToBytes(bgPatch.left);
      if (bgPatch.right) rightBytes = decodeBase64ToBytes(bgPatch.right);
    } catch {
      return;
    }

    const w = bgPatch.w;
    const h = bgPatch.h;
    if (topBytes.length < w * 3 || botBytes.length < w * 3) return;
    const has4Borders =
      leftBytes !== null &&
      rightBytes !== null &&
      leftBytes.length >= h * 3 &&
      rightBytes.length >= h * 3;

    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
    }

    const img = ctx.createImageData(w, h);
    const data = img.data;
    const denomX = Math.max(1, w - 1);
    const denomY = Math.max(1, h - 1);
    const featherPx = 2.0;

    for (let y = 0; y < h; ++y) {
      const v = y / denomY;
      const edgeY = Math.min((y + 0.5) / featherPx, (h - 0.5 - y) / featherPx, 1);

      for (let x = 0; x < w; ++x) {
        const u = x / denomX;
        const edgeX = Math.min((x + 0.5) / featherPx, (w - 0.5 - x) / featherPx, 1);
        const alpha = Math.round(255 * Math.max(0, Math.min(1, edgeX * edgeY)));

        const ti = x * 3;
        const bi = x * 3;
        const di = (y * w + x) * 4;

        for (let c = 0; c < 3; ++c) {
          const vert = topBytes[ti + c] * (1 - v) + botBytes[bi + c] * v;
          let val = vert;
          if (has4Borders) {
            const li = y * 3;
            const ri = y * 3;
            const horiz = leftBytes![li + c] * (1 - u) + rightBytes![ri + c] * u;
            const tl = (topBytes[c] + leftBytes![c]) * 0.5;
            const tr = (topBytes[(w - 1) * 3 + c] + rightBytes![c]) * 0.5;
            const bl = (botBytes[c] + leftBytes![(h - 1) * 3 + c]) * 0.5;
            const br = (botBytes[(w - 1) * 3 + c] + rightBytes![(h - 1) * 3 + c]) * 0.5;
            const corner =
              tl * (1 - u) * (1 - v) +
              tr * u * (1 - v) +
              bl * (1 - u) * v +
              br * u * v;
            val = vert + horiz - corner;
          }
          data[di + c] = Math.max(0, Math.min(255, Math.round(val)));
        }
        data[di + 3] = alpha;
      }
    }

    ctx.putImageData(img, 0, 0);
  }, [bgPatch]);

  const iconVh = toVh(typography.iconDiameterPx, 19.5, '1.81vh');
  const fontVh = toVh(typography.fontSizePx, 16.5, '1.53vh');
  const gapVh = toVh(typography.iconGapPx, 6.0, '0.55vh');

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

  return (
    <div
      ref={badgeRef}
      data-testid="vbucks-badge"
      style={{
        position: 'fixed',
        left: `${rect.xPct}%`,
        top: `${rect.yPct}%`,
        minWidth: `${rect.wPct}%`,
        height: `${rect.hPct}%`,
        zIndex: 90,
        background: 'transparent',
      }}
      className="select-none"
    >
      <div
        className={`relative w-full h-full flex items-center ${
          isPulsing ? 'animate-vbucks-gold' : ''
        } ${isShaking ? 'animate-vbucks-shake' : ''}`}
        style={{
          gap: gapVh,
          background: 'transparent',
          border: 'none',
          boxShadow: 'none',
        }}
      >
        {/* Sleek Pure White Circle Icon (1.81vh / 19.5px at 1080p) With Crisp Transparent V Cutout */}
        <div
          data-testid="vbucks-icon-box"
          className="relative flex items-center justify-center shrink-0"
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

        {/* Tight Text-Only 4-Border Patch (~76x17px at 1080p) + Razor-Sharp Geometric Sans-Serif Digits */}
        <div className="relative flex items-center">
          <div
            ref={textRegionRef}
            data-testid="vbucks-text-region"
            aria-hidden="true"
            style={{
              position: 'absolute',
              left: 0,
              top: '50%',
              transform: 'translateY(-50%)',
              width: '7.04vh',
              height: '1.58vh',
              pointerEvents: 'none',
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

          <span
            data-testid="vbucks-amount"
            className="relative z-10 inline-block whitespace-nowrap"
            style={{
              fontFamily: "'Montserrat', 'Plus Jakarta Sans', 'Inter', sans-serif",
              fontSize: fontVh,
              fontWeight: 800,
              letterSpacing: '0.02em',
              lineHeight: 1,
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
    </div>
  );
};
