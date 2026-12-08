import React, { useCallback, useEffect, useRef, useState } from 'react';

interface HoldConfirmButtonProps {
  label: string;
  sublabel?: string;
  holdDurationMs?: number;
  disabled?: boolean;
  insufficientBalance?: boolean;
  allowSpaceKey?: boolean;
  testId?: string;
  onInsufficientBalance?: () => void;
  onConfirm: () => void;
}

export const HoldConfirmButton: React.FC<HoldConfirmButtonProps> = ({
  label,
  sublabel,
  holdDurationMs = 1200,
  disabled = false,
  insufficientBalance = false,
  allowSpaceKey = true,
  testId = 'hold-confirm-btn',
  onInsufficientBalance,
  onConfirm,
}) => {
  const [progress, setProgress] = useState<number>(0);
  const [holding, setHolding] = useState<boolean>(false);

  const progressRef = useRef<number>(0);
  const holdingRef = useRef<boolean>(false);
  const completedRef = useRef<boolean>(false);
  const rafRef = useRef<number | null>(null);
  const lastTimeRef = useRef<number>(0);

  const onConfirmRef = useRef(onConfirm);
  onConfirmRef.current = onConfirm;

  const onInsufficientRef = useRef(onInsufficientBalance);
  onInsufficientRef.current = onInsufficientBalance;

  const stopAnim = useCallback(() => {
    if (rafRef.current !== null) {
      cancelAnimationFrame(rafRef.current);
      rafRef.current = null;
    }
  }, []);

  const tick = useCallback(
    (now: number) => {
      const dt = Math.max(0, Math.min(80, now - lastTimeRef.current));
      lastTimeRef.current = now;

      if (holdingRef.current) {
        const next = Math.min(1, progressRef.current + dt / holdDurationMs);
        progressRef.current = next;
        setProgress(next);

        if (next >= 1 && !completedRef.current) {
          completedRef.current = true;
          holdingRef.current = false;
          setHolding(false);
          stopAnim();
          onConfirmRef.current();
          return;
        }
        rafRef.current = requestAnimationFrame(tick);
      } else {
        // Drain smoothly back to 0 when released early
        const drainDurationMs = 240;
        const next = Math.max(0, progressRef.current - dt / drainDurationMs);
        progressRef.current = next;
        setProgress(next);

        if (next > 0) {
          rafRef.current = requestAnimationFrame(tick);
        } else {
          stopAnim();
        }
      }
    },
    [holdDurationMs, stopAnim]
  );

  const startHold = useCallback(() => {
    if (disabled || completedRef.current) return;
    if (insufficientBalance) {
      onInsufficientRef.current?.();
      return;
    }
    if (holdingRef.current) return;
    holdingRef.current = true;
    setHolding(true);
    lastTimeRef.current = performance.now();
    stopAnim();
    rafRef.current = requestAnimationFrame(tick);
  }, [disabled, insufficientBalance, stopAnim, tick]);

  const releaseHold = useCallback(() => {
    if (!holdingRef.current) return;
    holdingRef.current = false;
    setHolding(false);
    lastTimeRef.current = performance.now();
    stopAnim();
    if (progressRef.current > 0 && !completedRef.current) {
      rafRef.current = requestAnimationFrame(tick);
    }
  }, [stopAnim, tick]);

  useEffect(() => {
    completedRef.current = false;
    progressRef.current = 0;
    holdingRef.current = false;
    setProgress(0);
    setHolding(false);
    return () => stopAnim();
  }, [label, stopAnim]);

  useEffect(() => {
    if (!allowSpaceKey || disabled) return;

    const isEditableTarget = (target: EventTarget | null): boolean => {
      const el = target as HTMLElement | null;
      return Boolean(
        el &&
          (el.tagName === 'INPUT' ||
            el.tagName === 'TEXTAREA' ||
            el.tagName === 'SELECT' ||
            el.isContentEditable)
      );
    };

    const handleKeyDown = (e: KeyboardEvent) => {
      if (e.code !== 'Space' || e.repeat) return;
      if (isEditableTarget(e.target)) {
        return;
      }
      e.preventDefault();
      startHold();
    };

    const handleKeyUp = (e: KeyboardEvent) => {
      if (e.code !== 'Space') return;
      if (!isEditableTarget(e.target)) {
        e.preventDefault();
      }
      releaseHold();
    };

    window.addEventListener('keydown', handleKeyDown);
    window.addEventListener('keyup', handleKeyUp);
    window.addEventListener('blur', releaseHold);
    return () => {
      window.removeEventListener('keydown', handleKeyDown);
      window.removeEventListener('keyup', handleKeyUp);
      window.removeEventListener('blur', releaseHold);
    };
  }, [allowSpaceKey, disabled, releaseHold, startHold]);

  useEffect(() => {
    if (!holding) return;
    window.addEventListener('mouseup', releaseHold);
    return () => {
      window.removeEventListener('mouseup', releaseHold);
    };
  }, [holding, releaseHold]);

  const pct = Math.round(progress * 100);

  return (
    <button
      type="button"
      data-testid={testId}
      disabled={disabled}
      onMouseDown={(e) => {
        if (e.button === 0) startHold();
      }}
      onMouseUp={releaseHold}
      onMouseLeave={releaseHold}
      onTouchStart={startHold}
      onTouchEnd={releaseHold}
      onTouchCancel={releaseHold}
      aria-valuenow={pct}
      aria-valuemin={0}
      aria-valuemax={100}
      className={`fn-skew-btn fn-skew-btn-press relative w-full overflow-hidden rounded-[6px] transition-transform duration-100 select-none ${
        disabled
          ? 'opacity-55 cursor-not-allowed bg-slate-700 text-slate-300 border-2 border-white/15'
          : 'cursor-pointer bg-[#f7ff19] hover:bg-[#ffff52] text-[#090d16] border-2 border-white/85 shadow-[0_8px_28px_rgba(247,255,25,0.32)]'
      }`}
      style={{ height: '56px' }}
    >
      {/* Hold Progress Fill Layer */}
      <div
        data-testid={`${testId}-progress`}
        className="fn-skew-fill"
        style={{
          position: 'absolute',
          top: 0,
          left: 0,
          bottom: 0,
          width: `${progress * 100}%`,
          background:
            'linear-gradient(90deg, rgba(255, 255, 255, 0.42) 0%, rgba(255, 255, 255, 0.85) 95%, #ffffff 100%)',
          boxShadow: holding ? '4px 0 18px rgba(255, 255, 255, 0.9)' : 'none',
          pointerEvents: 'none',
        }}
      />

      {/* Button Text */}
      <div className="relative z-10 flex items-center justify-between px-5 h-full">
        <div className="flex items-center gap-2.5">
          {!disabled && (
            <span
              className="inline-flex items-center justify-center rounded px-1.5 py-0.5 text-[11px] font-black tracking-wider"
              style={{
                background: 'rgba(9, 13, 22, 0.14)',
                border: '1px solid rgba(9, 13, 22, 0.3)',
              }}
            >
              HOLD
            </span>
          )}
          <span className="fn-display fortnite-hud-text text-[24px] font-black tracking-wide leading-none">
            {label}
          </span>
        </div>

        {sublabel && (
          <span className="fn-display text-sm font-extrabold opacity-80 tracking-wider">
            {holding ? `${pct}%` : sublabel}
          </span>
        )}
      </div>
    </button>
  );
};
