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

  // Paint live interpolated vertical gradient patch over the real "V-BUCKS" text region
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
      const ty = y / denomY;
      const vEdge = Math.min(ty / 0.14, (1 - ty) / 0.14, 1);
      for (let x = 0; x < w; ++x) {
        const tx = x / Math.max(1, w - 1);
        const hEdge = Math.min(tx / 0.06, (1 - tx) / 0.08, 1);
        const alpha = Math.round(255 * Math.max(0, Math.min(1, vEdge * hEdge)));

        const si = x * 3;
        const r = Math.round(topBytes[si] + (botBytes[si] - topBytes[si]) * ty);
        const g = Math.round(topBytes[si + 1] + (botBytes[si + 1] - topBytes[si + 1]) * ty);
        const b = Math.round(topBytes[si + 2] + (botBytes[si + 2] - topBytes[si + 2]) * ty);

        const di = (y * w + x) * 4;
        data[di] = r;
        data[di + 1] = g;
        data[di + 2] = b;
        data[di + 3] = alpha;
      }
    }

    ctx.putImageData(img, 0, 0);
  }, [bgPatch]);

  const iconVh = toVh(typography.iconDiameterPx, 25.5, '2.38vh');
  const fontVh = toVh(typography.fontSizePx, 23.0, '2.15vh');
  const gapVh = toVh(typography.iconGapPx, 7.0, '0.68vh');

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
        {/* Pure White Circle Icon (2.38vh / ~25.5px at 1080p) With Transparent V Mask Cutout */}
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

        {/* Live Background Patch Canvas + Condensed Bare White HUD Balance (2.15vh / ~23px at 1080p) */}
        <div
          ref={textRegionRef}
          data-testid="vbucks-text-region"
          className="relative flex items-center h-full flex-1"
          style={{ minWidth: '7.4vh' }}
        >
          <canvas
            ref={patchCanvasRef}
            data-testid="vbucks-bg-patch"
            aria-hidden="true"
            style={{
              position: 'absolute',
              inset: '-2px -5px',
              width: 'calc(100% + 10px)',
              height: 'calc(100% + 4px)',
              pointerEvents: 'none',
              filter: 'blur(1.2px)',
              maskImage:
                'linear-gradient(to bottom, transparent 0%, black 18%, black 82%, transparent 100%)',
              WebkitMaskImage:
                'linear-gradient(to bottom, transparent 0%, black 18%, black 82%, transparent 100%)',
            }}
          />
          <span
            data-testid="vbucks-amount"
            className="relative z-10 inline-block"
            style={{
              fontFamily:
                "'Burbank Big Condensed', 'Anton', 'Barlow Condensed', sans-serif",
              fontSize: fontVh,
              fontWeight: 800,
              letterSpacing: '0.03em',
              lineHeight: 1,
              fontVariantNumeric: 'tabular-nums',
              transform: 'scaleX(0.92)',
              transformOrigin: 'left center',
              color: isShaking ? '#ff6b7a' : isRolling ? '#ffe77a' : '#ffffff',
              textShadow: isShaking
                ? '0 0 8px rgba(255, 76, 94, 0.85), 0 1px 3px rgba(0, 0, 0, 0.7)'
                : isRolling
                  ? '0 0 10px rgba(255, 215, 74, 0.85), 0 1px 3px rgba(0, 0, 0, 0.7)'
                  : '0 1px 3px rgba(0, 0, 0, 0.7)',
              WebkitTextStroke: '0px transparent',
            }}
          >
            {displayedBalance.toLocaleString('en-US')}
          </span>
        </div>
      </div>
    </div>
  );
};
