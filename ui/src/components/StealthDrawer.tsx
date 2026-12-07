import React, { useEffect, useState } from 'react';
import { AnimatePresence, motion } from 'framer-motion';
import { Crosshair, RotateCcw } from 'lucide-react';
import { VBucksIcon } from './VBucksIcon';

interface StealthDrawerProps {
  open: boolean;
  balance: number;
  interceptShopButtons: boolean;
  drawerRef: React.RefObject<HTMLDivElement>;
  onAddVBucks: (amount: number) => void;
  onSetVBucks: (amount: number) => void;
  onToggleCalibration: () => void;
  onToggleIntercept: () => void;
  onResetLayout: () => void;
  onClose: () => void;
}

const PRESETS = [1000, 2800, 5000, 13500];

export const StealthDrawer: React.FC<StealthDrawerProps> = ({
  open,
  balance,
  interceptShopButtons,
  drawerRef,
  onAddVBucks,
  onSetVBucks,
  onToggleCalibration,
  onToggleIntercept,
  onResetLayout,
  onClose,
}) => {
  const [customInput, setCustomInput] = useState<string>(String(balance));

  useEffect(() => {
    if (open) {
      setCustomInput(String(balance));
    }
  }, [open, balance]);

  const parsedAmount = Number.parseInt(customInput.replace(/[^0-9]/g, ''), 10);
  const isValidAmount = Number.isFinite(parsedAmount) && parsedAmount >= 0;

  const handleSet = (e: React.FormEvent) => {
    e.preventDefault();
    if (!isValidAmount) return;
    onSetVBucks(Math.min(9999999, parsedAmount));
  };

  const handleAddCustom = () => {
    if (!isValidAmount || parsedAmount === 0) return;
    onAddVBucks(Math.min(9999999, parsedAmount));
  };

  return (
    <AnimatePresence>
      {open && (
        <motion.div
          ref={drawerRef}
          data-testid="stealth-drawer"
          initial={{ opacity: 0, y: 18, scale: 0.96 }}
          animate={{ opacity: 1, y: 0, scale: 1 }}
          exit={{ opacity: 0, y: 14, scale: 0.96 }}
          transition={{ duration: 0.16, ease: 'easeOut' }}
          style={{
            position: 'fixed',
            right: '20px',
            bottom: '20px',
            width: '316px',
            zIndex: 120,
            background:
              'linear-gradient(180deg, rgba(10, 16, 30, 0.96) 0%, rgba(6, 10, 20, 0.98) 100%)',
            border: '1px solid rgba(130, 178, 255, 0.28)',
            boxShadow: '0 18px 42px rgba(0, 0, 0, 0.72), inset 0 1px 0 rgba(255, 255, 255, 0.08)',
            borderRadius: '10px',
            backdropFilter: 'blur(12px)',
          }}
          className="p-3.5 text-white select-none"
        >
          {/* Compact Header */}
          <div className="flex items-center justify-between mb-2.5 pb-2 border-b border-white/10">
            <div className="flex items-center gap-2">
              <VBucksIcon size={18} />
              <span className="fn-display text-sm font-bold tracking-wider text-sky-200">
                V-BUCKS CONTROL
              </span>
            </div>
            <div className="flex items-center gap-2">
              <span className="text-[11px] text-slate-400 font-semibold">SHIFT+V</span>
              <button
                type="button"
                onClick={onClose}
                className="text-xs px-1.5 py-0.5 rounded bg-white/10 hover:bg-white/20 text-slate-300 cursor-pointer"
                aria-label="Hide V-Bucks control"
              >
                ✕
              </button>
            </div>
          </div>

          {/* Custom Exact Amount Form */}
          <form onSubmit={handleSet} className="mb-2.5">
            <label
              htmlFor="custom-vbucks-input"
              className="block text-[11px] uppercase tracking-wider text-slate-400 mb-1"
            >
              Custom Amount
            </label>
            <div className="flex gap-1.5">
              <input
                id="custom-vbucks-input"
                data-testid="custom-vbucks-input"
                type="text"
                inputMode="numeric"
                value={customInput}
                onChange={(e) => setCustomInput(e.target.value.replace(/[^0-9]/g, ''))}
                placeholder="e.g. 25000"
                className="flex-1 min-w-0 px-2.5 py-1.5 rounded bg-black/50 border border-white/15 text-white text-sm font-bold focus:outline-none focus:border-yellow-300"
              />
              <button
                type="submit"
                data-testid="set-vbucks-btn"
                disabled={!isValidAmount}
                className="fn-display px-2.5 py-1.5 rounded bg-[#f7ff19] hover:bg-[#ffff5e] disabled:opacity-40 text-slate-950 font-extrabold text-xs tracking-wider cursor-pointer"
              >
                SET
              </button>
              <button
                type="button"
                data-testid="add-custom-vbucks-btn"
                disabled={!isValidAmount || parsedAmount === 0}
                onClick={handleAddCustom}
                className="fn-display px-2.5 py-1.5 rounded bg-sky-600/80 hover:bg-sky-500 disabled:opacity-40 text-white font-bold text-xs tracking-wider cursor-pointer"
              >
                + ADD
              </button>
            </div>
          </form>

          {/* Quick Presets */}
          <div className="grid grid-cols-4 gap-1.5 mb-3">
            {PRESETS.map((amt) => (
              <button
                key={amt}
                type="button"
                data-testid={`preset-${amt}`}
                onClick={() => onAddVBucks(amt)}
                className="fn-display py-1.5 px-1 rounded bg-white/8 hover:bg-white/18 border border-white/12 text-xs font-bold text-yellow-200 transition cursor-pointer"
              >
                +{amt.toLocaleString('en-US')}
              </button>
            ))}
          </div>

          {/* Calibration & Shop Intercept Actions */}
          <div className="space-y-1.5 pt-2 border-t border-white/10">
            <div className="flex items-center gap-1.5">
              <button
                type="button"
                data-testid="drawer-calibrate-btn"
                onClick={onToggleCalibration}
                className="fn-display flex-1 inline-flex items-center justify-center gap-1.5 py-1.5 px-2.5 rounded bg-[#f7ff19]/15 hover:bg-[#f7ff19]/25 border border-[#f7ff19]/45 text-[#f7ff19] text-xs font-bold tracking-wider cursor-pointer"
              >
                <Crosshair size={13} />
                CALIBRATE (F9)
              </button>
              <button
                type="button"
                data-testid="drawer-reset-layout-btn"
                onClick={onResetLayout}
                title="Reset Layout Defaults"
                className="fn-display inline-flex items-center justify-center gap-1 py-1.5 px-2.5 rounded bg-white/8 hover:bg-white/15 border border-white/15 text-slate-300 text-xs font-bold tracking-wider cursor-pointer"
              >
                <RotateCcw size={12} />
                RESET
              </button>
            </div>

            <button
              type="button"
              data-testid="toggle-intercept-btn"
              onClick={onToggleIntercept}
              className={`fn-display w-full py-1.5 px-2.5 rounded border text-xs font-bold tracking-wider cursor-pointer ${
                interceptShopButtons
                  ? 'bg-emerald-500/20 border-emerald-400/45 text-emerald-200 hover:bg-emerald-500/30'
                  : 'bg-white/8 border-white/15 text-slate-300 hover:bg-white/15'
              }`}
            >
              SHOP HITBOXES (F2): {interceptShopButtons ? 'ACTIVE' : 'PAUSED'}
            </button>

            <div className="text-[10px] text-slate-400 text-center pt-0.5">
              Hotkeys: F3 Purchase • F4 Gift • F9 Align • NumPad+ +1,000
            </div>
          </div>
        </motion.div>
      )}
    </AnimatePresence>
  );
};
