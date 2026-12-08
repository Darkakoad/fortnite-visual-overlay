import React, { useCallback, useEffect, useRef, useState } from 'react';
import {
  CalibrationTargetKey,
  NormalizedRect,
  OverlayLayout,
  ScreenMode,
  VbucksTypography,
} from '../types/shop';
import { DEFAULT_OVERLAY_LAYOUT } from '../data/giftConfig';

interface CalibrationOverlayProps {
  layout: OverlayLayout;
  viewportWidth: number;
  viewportHeight: number;
  screenMode?: ScreenMode;
  fontStatus?: 'loaded' | 'not_found';
  fontFileName?: string;
  onLoadFont?: () => void;
  onUpdateLayout: (next: OverlayLayout) => void;
  onClose: () => void;
}

type ResizeHandle = 'nw' | 'n' | 'ne' | 'e' | 'se' | 's' | 'sw' | 'w';

interface DragSession {
  key: CalibrationTargetKey;
  mode: 'move' | 'resize';
  handle?: ResizeHandle;
  startX: number;
  startY: number;
  startRect: NormalizedRect;
}

const TARGET_META: Array<{
  key: CalibrationTargetKey;
  label: string;
  color: string;
  badgeBg: string;
}> = [
  {
    key: 'vbucks',
    label: '1. V-BUCKS HUD (ICON + TEXT)',
    color: '#f7ff19',
    badgeBg: 'rgba(247, 255, 25, 0.92)',
  },
  {
    key: 'purchaseBtn',
    label: '2. PURCHASE HITBOX',
    color: '#4ade80',
    badgeBg: 'rgba(74, 222, 128, 0.92)',
  },
  {
    key: 'giftBtn',
    label: '3. BUY AS A GIFT HITBOX',
    color: '#38bdf8',
    badgeBg: 'rgba(56, 189, 248, 0.92)',
  },
];

const HANDLES: Array<{ id: ResizeHandle; style: React.CSSProperties; cursor: string }> = [
  { id: 'nw', style: { top: -5, left: -5 }, cursor: 'nwse-resize' },
  { id: 'n', style: { top: -5, left: '50%', transform: 'translateX(-50%)' }, cursor: 'ns-resize' },
  { id: 'ne', style: { top: -5, right: -5 }, cursor: 'nesw-resize' },
  { id: 'e', style: { top: '50%', right: -5, transform: 'translateY(-50%)' }, cursor: 'ew-resize' },
  { id: 'se', style: { bottom: -5, right: -5 }, cursor: 'nwse-resize' },
  { id: 's', style: { bottom: -5, left: '50%', transform: 'translateX(-50%)' }, cursor: 'ns-resize' },
  { id: 'sw', style: { bottom: -5, left: -5 }, cursor: 'nesw-resize' },
  { id: 'w', style: { top: '50%', left: -5, transform: 'translateY(-50%)' }, cursor: 'ew-resize' },
];

function clampRect(r: NormalizedRect, minWPct: number, minHPct: number): NormalizedRect {
  const wPct = Math.max(minWPct, Math.min(95, r.wPct));
  const hPct = Math.max(minHPct, Math.min(95, r.hPct));
  const xPct = Math.max(0, Math.min(100 - wPct, r.xPct));
  const yPct = Math.max(0, Math.min(100 - hPct, r.yPct));
  return {
    xPct: Number(xPct.toFixed(4)),
    yPct: Number(yPct.toFixed(4)),
    wPct: Number(wPct.toFixed(4)),
    hPct: Number(hPct.toFixed(4)),
  };
}

export const CalibrationOverlay: React.FC<CalibrationOverlayProps> = ({
  layout,
  viewportWidth,
  viewportHeight,
  screenMode = 'lobby',
  fontStatus = 'not_found',
  fontFileName = '',
  onLoadFont,
  onUpdateLayout,
  onClose,
}) => {
  const [selected, setSelected] = useState<CalibrationTargetKey>('vbucks');
  const [snapGuideX, setSnapGuideX] = useState<number | null>(null);
  const [toolbarOffset, setToolbarOffset] = useState<{ dx: number; dy: number }>({
    dx: 0,
    dy: 0,
  });
  const [draggingToolbar, setDraggingToolbar] = useState<boolean>(false);
  const dragRef = useRef<DragSession | null>(null);
  const toolbarDragRef = useRef<{
    startX: number;
    startY: number;
    origDx: number;
    origDy: number;
  } | null>(null);
  const layoutRef = useRef(layout);
  layoutRef.current = layout;

  const vw = Math.max(320, viewportWidth || 1920);
  const vh = Math.max(240, viewportHeight || 1080);

  const nudgeSelected = useCallback(
    (dxPx: number, dyPx: number, resizeMode: boolean) => {
      const cur = layoutRef.current;
      const r = cur[selected];
      const dxPct = (dxPx / vw) * 100;
      const dyPct = (dyPx / vh) * 100;
      const minWPct = (24 / vw) * 100;
      const minHPct = (16 / vh) * 100;

      const updated = resizeMode
        ? clampRect(
            { ...r, wPct: r.wPct + dxPct, hPct: r.hPct + dyPct },
            minWPct,
            minHPct
          )
        : clampRect(
            { ...r, xPct: r.xPct + dxPct, yPct: r.yPct + dyPct },
            minWPct,
            minHPct
          );

      onUpdateLayout({ ...cur, [selected]: updated });
    },
    [selected, vw, vh, onUpdateLayout]
  );

  useEffect(() => {
    const onKeyDown = (e: KeyboardEvent) => {
      if (e.key === '1') {
        e.preventDefault();
        setSelected('vbucks');
        return;
      }
      if (e.key === '2') {
        e.preventDefault();
        setSelected('purchaseBtn');
        return;
      }
      if (e.key === '3') {
        e.preventDefault();
        setSelected('giftBtn');
        return;
      }
      if (e.key === 'Escape') {
        e.preventDefault();
        onClose();
        return;
      }

      const step = 1;
      if (e.key === 'ArrowLeft') {
        e.preventDefault();
        nudgeSelected(-step, 0, e.shiftKey);
      } else if (e.key === 'ArrowRight') {
        e.preventDefault();
        nudgeSelected(step, 0, e.shiftKey);
      } else if (e.key === 'ArrowUp') {
        e.preventDefault();
        nudgeSelected(0, -step, e.shiftKey);
      } else if (e.key === 'ArrowDown') {
        e.preventDefault();
        nudgeSelected(0, step, e.shiftKey);
      }
    };

    window.addEventListener('keydown', onKeyDown);
    return () => window.removeEventListener('keydown', onKeyDown);
  }, [nudgeSelected, onClose]);

  useEffect(() => {
    const onMouseMove = (e: MouseEvent) => {
      const tbDrag = toolbarDragRef.current;
      if (tbDrag) {
        setToolbarOffset({
          dx: tbDrag.origDx + (e.clientX - tbDrag.startX),
          dy: tbDrag.origDy + (e.clientY - tbDrag.startY),
        });
        return;
      }

      const drag = dragRef.current;
      if (!drag) return;

      const dxPct = ((e.clientX - drag.startX) / vw) * 100;
      const dyPct = ((e.clientY - drag.startY) / vh) * 100;
      const minWPct = (24 / vw) * 100;
      const minHPct = (16 / vh) * 100;
      const snapThresholdPct = (6 / vw) * 100;

      let nextRect: NormalizedRect = { ...drag.startRect };

      if (drag.mode === 'move') {
        nextRect.xPct = drag.startRect.xPct + dxPct;
        nextRect.yPct = drag.startRect.yPct + dyPct;
      } else if (drag.handle) {
        const h = drag.handle;
        if (h.includes('e')) {
          nextRect.wPct = drag.startRect.wPct + dxPct;
        }
        if (h.includes('s')) {
          nextRect.hPct = drag.startRect.hPct + dyPct;
        }
        if (h.includes('w')) {
          const maxLeft = drag.startRect.xPct + drag.startRect.wPct - minWPct;
          const newX = Math.min(maxLeft, drag.startRect.xPct + dxPct);
          nextRect.wPct = drag.startRect.xPct + drag.startRect.wPct - newX;
          nextRect.xPct = newX;
        }
        if (h.includes('n')) {
          const maxTop = drag.startRect.yPct + drag.startRect.hPct - minHPct;
          const newY = Math.min(maxTop, drag.startRect.yPct + dyPct);
          nextRect.hPct = drag.startRect.yPct + drag.startRect.hPct - newY;
          nextRect.yPct = newY;
        }
      }

      // Snap PURCHASE and BUY AS A GIFT edges/widths cleanly to each other
      let guide: number | null = null;
      const siblingKey: CalibrationTargetKey | null =
        drag.key === 'purchaseBtn'
          ? 'giftBtn'
          : drag.key === 'giftBtn'
            ? 'purchaseBtn'
            : null;
      if (siblingKey) {
        const sibling = layoutRef.current[siblingKey];
        if (Math.abs(nextRect.xPct - sibling.xPct) <= snapThresholdPct) {
          nextRect.xPct = sibling.xPct;
          guide = sibling.xPct;
        }
        if (
          drag.mode === 'resize' &&
          Math.abs(nextRect.wPct - sibling.wPct) <= snapThresholdPct
        ) {
          nextRect.wPct = sibling.wPct;
        }
      }
      setSnapGuideX(guide);

      const clamped = clampRect(nextRect, minWPct, minHPct);
      onUpdateLayout({ ...layoutRef.current, [drag.key]: clamped });
    };

    const onMouseUp = () => {
      if (toolbarDragRef.current) {
        toolbarDragRef.current = null;
        setDraggingToolbar(false);
      }
      if (dragRef.current) {
        dragRef.current = null;
        setSnapGuideX(null);
      }
    };

    window.addEventListener('mousemove', onMouseMove);
    window.addEventListener('mouseup', onMouseUp);
    return () => {
      window.removeEventListener('mousemove', onMouseMove);
      window.removeEventListener('mouseup', onMouseUp);
    };
  }, [vw, vh, onUpdateLayout]);

  const startDrag = (
    e: React.MouseEvent,
    key: CalibrationTargetKey,
    mode: 'move' | 'resize',
    handle?: ResizeHandle
  ) => {
    e.preventDefault();
    e.stopPropagation();
    setSelected(key);
    dragRef.current = {
      key,
      mode,
      handle,
      startX: e.clientX,
      startY: e.clientY,
      startRect: layout[key],
    };
  };

  const selRect = layout[selected];
  const selPx = {
    x: Math.round((selRect.xPct / 100) * vw),
    y: Math.round((selRect.yPct / 100) * vh),
    w: Math.round((selRect.wPct / 100) * vw),
    h: Math.round((selRect.hPct / 100) * vh),
  };

  const updateTypo = (patch: Partial<VbucksTypography>) => {
    onUpdateLayout({
      ...layout,
      typography: { ...layout.typography, ...patch },
    });
  };

  const activeXPct =
    screenMode === 'shop' ? (layout.shopVbucksXPct ?? 91.8) : layout.vbucks.xPct;
  const activeX1920Px = (activeXPct / 100) * 1920;

  const activeYPct =
    screenMode === 'shop' ? (layout.shopVbucksYPct ?? 4.25) : layout.vbucks.yPct;
  const activeY1080Px = (activeYPct / 100) * 1080;

  const activeTextXOffset =
    screenMode === 'shop'
      ? (layout.shopTextXOffsetPx ?? 0)
      : (layout.typography.textXOffsetPx ?? 0);

  const setActiveX1920Px = (nextPx: number) => {
    const clampedPx = Math.max(0, Math.min(1920, Number(nextPx.toFixed(1))));
    const nextXPct = Number(((clampedPx / 1920) * 100).toFixed(4));
    if (screenMode === 'shop') {
      onUpdateLayout({
        ...layout,
        shopVbucksXPct: nextXPct,
      });
    } else {
      onUpdateLayout({
        ...layout,
        vbucks: { ...layout.vbucks, xPct: nextXPct },
      });
    }
  };

  const setActiveY1080Px = (nextPx: number) => {
    const clampedPx = Math.max(0, Math.min(160, Number(nextPx.toFixed(1))));
    const nextYPct = Number(((clampedPx / 1080) * 100).toFixed(4));
    if (screenMode === 'shop') {
      onUpdateLayout({
        ...layout,
        shopVbucksYPct: nextYPct,
      });
    } else {
      onUpdateLayout({
        ...layout,
        vbucks: { ...layout.vbucks, yPct: nextYPct },
      });
    }
  };

  const setActiveTextXOffset = (nextOffset: number) => {
    const clamped = Math.max(-20, Math.min(20, Number(nextOffset.toFixed(1))));
    if (screenMode === 'shop') {
      onUpdateLayout({
        ...layout,
        shopTextXOffsetPx: clamped,
      });
    } else {
      updateTypo({ textXOffsetPx: clamped });
    }
  };

  return (
    <div
      data-testid="calibration-overlay"
      className="fixed inset-0 z-[110] pointer-events-auto select-none"
      style={{ background: 'rgba(4, 8, 18, 0.28)' }}
    >
      {/* Snap alignment line */}
      {snapGuideX !== null && (
        <div
          aria-hidden="true"
          style={{
            position: 'fixed',
            left: `${snapGuideX}%`,
            top: 0,
            bottom: 0,
            width: '1px',
            background: '#38bdf8',
            boxShadow: '0 0 8px #38bdf8',
            pointerEvents: 'none',
          }}
        />
      )}

      {/* Movable Calibration Toolbar (Spawns at top: 22% centered, below top nav & V-Bucks) */}
      <div
        data-testid="calibration-toolbar"
        style={{
          position: 'fixed',
          top: '22%',
          left: '50%',
          transform: `translate(calc(-50% + ${toolbarOffset.dx}px), ${toolbarOffset.dy}px)`,
          background: 'rgba(8, 13, 28, 0.94)',
          backdropFilter: 'blur(10px)',
          zIndex: 130,
        }}
        className="flex flex-col gap-2 px-4 py-2.5 rounded-lg border border-sky-300/40 text-white shadow-2xl max-w-[92vw]"
      >
        <div
          data-testid="calibration-drag-handle"
          onMouseDown={(e) => {
            if ((e.target as HTMLElement).closest('button')) return;
            e.preventDefault();
            e.stopPropagation();
            setDraggingToolbar(true);
            toolbarDragRef.current = {
              startX: e.clientX,
              startY: e.clientY,
              origDx: toolbarOffset.dx,
              origDy: toolbarOffset.dy,
            };
          }}
          style={{ cursor: draggingToolbar ? 'grabbing' : 'grab' }}
          className="flex flex-wrap items-center gap-3 pb-1"
        >
          <span className="fn-display text-sm font-black tracking-wider text-[#f7ff19]">
            ⋮⋮ CALIBRATION (F9)
          </span>
          <span className="text-[11px] text-slate-300">
            Drag header to move • Drag/Resize boxes • Arrows = 1px nudge
          </span>
          <span
            data-testid="calibration-coords"
            className="px-2 py-0.5 rounded bg-black/55 border border-white/15 font-mono text-[11px] text-sky-200"
          >
            {selected}: {selPx.x},{selPx.y} ({selPx.w}x{selPx.h}px) | {selRect.xPct.toFixed(1)}%,{selRect.yPct.toFixed(1)}%
          </span>
          <button
            type="button"
            data-testid="calibration-load-font-btn"
            onClick={() => onLoadFont?.()}
            className="fn-display px-2.5 py-1 rounded bg-sky-500/20 hover:bg-sky-500/35 border border-sky-400/50 text-sky-200 text-xs font-bold tracking-wider cursor-pointer"
          >
            LOAD FONT (.OTF/.TTF)
          </button>
          <span
            data-testid="calibration-font-status"
            title={fontFileName || undefined}
            className={`px-2 py-0.5 rounded border font-mono text-[10px] font-bold tracking-wider ${
              fontStatus === 'loaded'
                ? 'bg-emerald-500/20 border-emerald-400/60 text-emerald-300'
                : 'bg-rose-500/20 border-rose-400/60 text-rose-300'
            }`}
          >
            {fontStatus === 'loaded' ? 'FONT: LOADED' : 'FONT: NOT FOUND'}
          </span>
          <button
            type="button"
            data-testid="calibration-reset-btn"
            onClick={() => onUpdateLayout(DEFAULT_OVERLAY_LAYOUT)}
            className="fn-display px-2.5 py-1 rounded bg-white/10 hover:bg-white/20 text-xs font-bold tracking-wider cursor-pointer"
          >
            RESET
          </button>
          <button
            type="button"
            data-testid="calibration-done-btn"
            onClick={onClose}
            className="fn-display px-3 py-1 rounded bg-[#f7ff19] hover:bg-[#ffff66] text-slate-950 text-xs font-black tracking-wider cursor-pointer"
          >
            DONE (F9)
          </button>
        </div>

        {/* Live V-Bucks HUD Size Sliders (saved to overlay_layout.json) */}
        <div className="flex flex-wrap items-center gap-4 pt-1.5 border-t border-white/10 text-[11px] text-slate-200">
          <label className="flex items-center gap-2">
            <span className="text-sky-200 font-semibold whitespace-nowrap">
              Icon Diameter ({layout.typography.iconDiameterPx.toFixed(1)}px)
            </span>
            <input
              type="range"
              data-testid="slider-icon-diameter"
              min={14}
              max={34}
              step={0.5}
              value={layout.typography.iconDiameterPx}
              onChange={(e) => updateTypo({ iconDiameterPx: Number(e.target.value) })}
              className="w-24 accent-[#f7ff19] cursor-pointer"
            />
          </label>
          <label className="flex items-center gap-2">
            <span className="text-sky-200 font-semibold whitespace-nowrap">
              Number Font Size ({layout.typography.fontSizePx.toFixed(1)}px)
            </span>
            <input
              type="range"
              data-testid="slider-font-size"
              min={12}
              max={30}
              step={0.5}
              value={layout.typography.fontSizePx}
              onChange={(e) => updateTypo({ fontSizePx: Number(e.target.value) })}
              className="w-24 accent-[#f7ff19] cursor-pointer"
            />
          </label>
          <label className="flex items-center gap-2">
            <span className="text-sky-200 font-semibold whitespace-nowrap">
              Icon-to-Number Gap ({layout.typography.iconGapPx.toFixed(1)}px)
            </span>
            <input
              type="range"
              data-testid="slider-icon-gap"
              min={2}
              max={14}
              step={0.5}
              value={layout.typography.iconGapPx}
              onChange={(e) => updateTypo({ iconGapPx: Number(e.target.value) })}
              className="w-24 accent-[#f7ff19] cursor-pointer"
            />
          </label>
          <label className="flex items-center gap-2">
            <span className="text-sky-200 font-semibold whitespace-nowrap">
              Cover Width ({(layout.typography.coverWidthPx ?? 115).toFixed(0)}px)
            </span>
            <input
              type="range"
              data-testid="slider-cover-width"
              min={80}
              max={150}
              step={1}
              value={layout.typography.coverWidthPx ?? 115}
              onChange={(e) => updateTypo({ coverWidthPx: Number(e.target.value) })}
              className="w-24 accent-[#f7ff19] cursor-pointer"
            />
          </label>
        </div>

        {/* Dedicated X & Y Position (per Lobby/Shop mode) + Digit X & Y Baseline Offsets */}
        <div className="flex flex-wrap items-center gap-4 pt-1.5 border-t border-white/10 text-[11px] text-slate-200">
          <span
            data-testid="calibration-screen-mode"
            className="px-2 py-0.5 rounded bg-sky-500/20 border border-sky-400/40 font-mono text-[10px] font-bold text-sky-200"
          >
            MODE: {screenMode === 'shop' ? 'SHOP' : 'LOBBY'}
          </span>
          <div className="flex items-center gap-2">
            <span className="text-sky-200 font-semibold whitespace-nowrap">
              X Position ({activeX1920Px.toFixed(1)}px)
            </span>
            <input
              type="range"
              data-testid="slider-x-position"
              min={0}
              max={1920}
              step={0.5}
              value={Number(activeX1920Px.toFixed(1))}
              onChange={(e) => setActiveX1920Px(Number(e.target.value))}
              className="w-28 accent-[#f7ff19] cursor-pointer"
            />
            <button
              type="button"
              data-testid="btn-x-left"
              onClick={() => setActiveX1920Px(activeX1920Px - 1)}
              className="px-1.5 py-0.5 rounded bg-white/10 hover:bg-white/20 border border-white/15 font-mono text-[10px] font-bold cursor-pointer"
            >
              ◀ -1px
            </button>
            <button
              type="button"
              data-testid="btn-x-right"
              onClick={() => setActiveX1920Px(activeX1920Px + 1)}
              className="px-1.5 py-0.5 rounded bg-white/10 hover:bg-white/20 border border-white/15 font-mono text-[10px] font-bold cursor-pointer"
            >
              ▶ +1px
            </button>
          </div>
          <div className="flex items-center gap-2">
            <span className="text-sky-200 font-semibold whitespace-nowrap">
              Y Position ({activeY1080Px.toFixed(1)}px)
            </span>
            <input
              type="range"
              data-testid="slider-y-position"
              min={0}
              max={160}
              step={0.5}
              value={Number(activeY1080Px.toFixed(1))}
              onChange={(e) => setActiveY1080Px(Number(e.target.value))}
              className="w-28 accent-[#f7ff19] cursor-pointer"
            />
            <button
              type="button"
              data-testid="btn-y-up"
              onClick={() => setActiveY1080Px(activeY1080Px - 1)}
              className="px-1.5 py-0.5 rounded bg-white/10 hover:bg-white/20 border border-white/15 font-mono text-[10px] font-bold cursor-pointer"
            >
              ▲ -1px
            </button>
            <button
              type="button"
              data-testid="btn-y-down"
              onClick={() => setActiveY1080Px(activeY1080Px + 1)}
              className="px-1.5 py-0.5 rounded bg-white/10 hover:bg-white/20 border border-white/15 font-mono text-[10px] font-bold cursor-pointer"
            >
              ▼ +1px
            </button>
          </div>
          <div className="flex items-center gap-2">
            <span className="text-sky-200 font-semibold whitespace-nowrap">
              Text X-Offset ({activeTextXOffset.toFixed(1)}px)
            </span>
            <input
              type="range"
              data-testid="slider-text-x-offset"
              min={-20}
              max={20}
              step={0.5}
              value={activeTextXOffset}
              onChange={(e) => setActiveTextXOffset(Number(e.target.value))}
              className="w-24 accent-[#f7ff19] cursor-pointer"
            />
            <button
              type="button"
              data-testid="btn-text-x-left"
              onClick={() => setActiveTextXOffset(activeTextXOffset - 0.5)}
              className="px-1.5 py-0.5 rounded bg-white/10 hover:bg-white/20 border border-white/15 font-mono text-[10px] font-bold cursor-pointer"
            >
              ◀ -0.5px
            </button>
            <button
              type="button"
              data-testid="btn-text-x-right"
              onClick={() => setActiveTextXOffset(activeTextXOffset + 0.5)}
              className="px-1.5 py-0.5 rounded bg-white/10 hover:bg-white/20 border border-white/15 font-mono text-[10px] font-bold cursor-pointer"
            >
              ▶ +0.5px
            </button>
          </div>
          <label className="flex items-center gap-2">
            <span className="text-sky-200 font-semibold whitespace-nowrap">
              Text Y-Offset ({(layout.typography.textYOffsetPx ?? 0).toFixed(1)}px)
            </span>
            <input
              type="range"
              data-testid="slider-text-y-offset"
              min={-8}
              max={8}
              step={0.5}
              value={layout.typography.textYOffsetPx ?? 0}
              onChange={(e) => updateTypo({ textYOffsetPx: Number(e.target.value) })}
              className="w-24 accent-[#f7ff19] cursor-pointer"
            />
          </label>
        </div>
      </div>

      {/* Draggable & Resizable Calibration Frames */}
      {TARGET_META.map((meta) => {
        const rect = layout[meta.key];
        const isSelected = selected === meta.key;

        return (
          <div
            key={meta.key}
            data-testid={`calib-frame-${meta.key}`}
            onMouseDown={(e) => startDrag(e, meta.key, 'move')}
            style={{
              position: 'fixed',
              left: `${rect.xPct}%`,
              top: `${rect.yPct}%`,
              width: `${rect.wPct}%`,
              height: `${rect.hPct}%`,
              border: `2px ${isSelected ? 'solid' : 'dashed'} ${meta.color}`,
              background: `${meta.color}1e`,
              boxShadow: isSelected
                ? `0 0 0 1px rgba(255,255,255,0.6), 0 0 18px ${meta.color}66`
                : 'none',
              cursor: 'move',
              zIndex: isSelected ? 125 : 120,
            }}
          >
            {/* Label Tag */}
            <div
              style={{
                position: 'absolute',
                left: '-2px',
                top: meta.key === 'vbucks' ? 'calc(100% + 4px)' : '-22px',
                background: meta.badgeBg,
                color: '#090d16',
                padding: '1px 7px',
                borderRadius: '4px',
                fontSize: '11px',
                fontWeight: 900,
                letterSpacing: '0.04em',
                whiteSpace: 'nowrap',
                pointerEvents: 'none',
              }}
              className="fn-display"
            >
              {meta.label}
            </div>

            {/* 8 Resize Handles */}
            {HANDLES.map((h) => (
              <div
                key={h.id}
                data-testid={`calib-handle-${meta.key}-${h.id}`}
                onMouseDown={(e) => startDrag(e, meta.key, 'resize', h.id)}
                style={{
                  position: 'absolute',
                  width: '10px',
                  height: '10px',
                  borderRadius: '2px',
                  background: '#ffffff',
                  border: `2px solid ${meta.color}`,
                  cursor: h.cursor,
                  ...h.style,
                }}
              />
            ))}
          </div>
        );
      })}
    </div>
  );
};
