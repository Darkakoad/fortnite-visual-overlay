import React, { useEffect, useRef, useState } from 'react';
import { NormalizedRect } from '../types/shop';
import { VBucksIcon } from './VBucksIcon';

interface VBucksBadgeProps {
  balance: number;
  shakeNonce: number;
  rect: NormalizedRect;
  viewportWidth: number;
  viewportHeight: number;
  badgeRef: React.RefObject<HTMLDivElement>;
  onStealthAdd2800: () => void;
}

export const VBucksBadge: React.FC<VBucksBadgeProps> = ({
  balance,
  shakeNonce,
  rect,
  viewportHeight,
  badgeRef,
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

  const boxHeightPx = Math.max(22, (rect.hPct / 100) * (viewportHeight || 1080));
  const coinSize = Math.max(16, Math.round(boxHeightPx * 0.68));
  const fontSizePx = Math.max(14, Math.round(boxHeightPx * 0.62));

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
      }}
      className="select-none"
    >
      <div
        className={`relative w-full h-full flex items-center justify-between gap-1.5 rounded-[6px] px-2 transition-colors duration-200 ${
          isPulsing ? 'animate-vbucks-gold' : ''
        } ${isShaking ? 'animate-vbucks-shake' : ''}`}
        style={{
          backgroundColor: isShaking ? '#4d101c' : '#111625',
          border: isShaking
            ? '1.5px solid #ff4c5e'
            : isRolling
              ? '1.5px solid #ffd74a'
              : '1.5px solid rgba(154, 198, 255, 0.28)',
          boxShadow: isShaking
            ? '0 0 18px rgba(255, 62, 82, 0.7)'
            : '0 2px 10px rgba(0, 0, 0, 0.55), inset 0 1px 0 rgba(255, 255, 255, 0.1)',
        }}
      >
        {/* Invisible Hotspot Directly Over V-Bucks Coin Icon */}
        <div
          className="relative flex items-center justify-center shrink-0"
          style={{ width: `${coinSize}px`, height: `${coinSize}px` }}
        >
          <VBucksIcon size={coinSize} />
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

        {/* Tabular Condensed Balance */}
        <span
          data-testid="vbucks-amount"
          className="fn-display font-extrabold tracking-wide leading-none pr-0.5"
          style={{
            fontSize: `${fontSizePx}px`,
            fontVariantNumeric: 'tabular-nums',
            color: isShaking ? '#ff6b7a' : isRolling ? '#ffe77a' : '#ffffff',
            textShadow: isRolling
              ? '0 0 10px rgba(255, 214, 70, 0.85)'
              : '0 1px 2px rgba(0, 0, 0, 0.85)',
          }}
        >
          {displayedBalance.toLocaleString('en-US')}
        </span>
      </div>
    </div>
  );
};
