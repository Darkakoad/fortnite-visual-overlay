import React, { useEffect, useRef, useState } from 'react';
import { HudAlignment } from '../types/shop';
import { VBucksIcon } from './VBucksIcon';

interface VBucksBadgeProps {
  balance: number;
  shakeNonce: number;
  hudScale: number;
  alignment: HudAlignment;
  badgeRef: React.RefObject<HTMLDivElement>;
  onStealthAdd2800: () => void;
}

export const VBucksBadge: React.FC<VBucksBadgeProps> = ({
  balance,
  shakeNonce,
  hudScale,
  alignment,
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

  const effectiveScale = Math.max(0.65, Math.min(2.2, hudScale * alignment.hudScale));
  const topPx = 20 * effectiveScale + alignment.vbucksOffsetY;
  const rightPx = 176 * effectiveScale - alignment.vbucksOffsetX;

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
        top: `${topPx}px`,
        right: `${rightPx}px`,
        transform: `scale(${effectiveScale})`,
        transformOrigin: 'top right',
        zIndex: 90,
      }}
      className="select-none"
    >
      <div
        className={`relative flex items-center gap-2 rounded-[7px] px-2.5 py-1.5 transition-colors duration-200 ${
          isPulsing ? 'animate-vbucks-gold' : ''
        } ${isShaking ? 'animate-vbucks-shake' : ''}`}
        style={{
          background: isShaking
            ? 'linear-gradient(180deg, rgba(84, 14, 24, 0.94) 0%, rgba(44, 8, 14, 0.95) 100%)'
            : 'linear-gradient(180deg, rgba(11, 20, 40, 0.9) 0%, rgba(6, 12, 26, 0.92) 100%)',
          border: isShaking
            ? '1.5px solid rgba(255, 76, 94, 0.95)'
            : isRolling
              ? '1.5px solid rgba(255, 215, 74, 0.85)'
              : '1.5px solid rgba(154, 198, 255, 0.24)',
          boxShadow: isShaking
            ? '0 0 18px rgba(255, 62, 82, 0.65)'
            : '0 4px 16px rgba(0, 0, 0, 0.45), inset 0 1px 0 rgba(255, 255, 255, 0.14)',
          minWidth: '108px',
          height: '38px',
        }}
      >
        {/* Invisible Hotspot Directly Over V-Bucks Coin Icon */}
        <div className="relative flex items-center justify-center w-[26px] h-[26px] shrink-0">
          <VBucksIcon size={25} />
          <button
            type="button"
            tabIndex={-1}
            data-testid="vbucks-coin-hotspot"
            aria-label="V-Bucks"
            onDoubleClick={handleCoinDoubleClick}
            onContextMenu={handleCoinContextMenu}
            onMouseDown={(e) => {
              // Prevent focus grab on left or right click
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
          className="fn-display font-extrabold tracking-wide leading-none pr-1"
          style={{
            fontSize: '23px',
            fontVariantNumeric: 'tabular-nums',
            color: isShaking ? '#ff6b7a' : isRolling ? '#ffe77a' : '#ffffff',
            textShadow: isRolling
              ? '0 0 12px rgba(255, 214, 70, 0.85), 0 1px 2px rgba(0,0,0,0.85)'
              : '0 1px 3px rgba(0, 0, 0, 0.9)',
            transition: 'color 0.2s ease',
          }}
        >
          {displayedBalance.toLocaleString('en-US')}
        </span>
      </div>
    </div>
  );
};
