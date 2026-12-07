import React from 'react';
import { AnimatePresence, motion } from 'framer-motion';
import { VBucksIcon } from './VBucksIcon';

interface NotEnoughVBucksToastProps {
  message: string | null;
  needed: number;
  toastRef: React.RefObject<HTMLDivElement>;
  onDismiss: () => void;
}

export const NotEnoughVBucksToast: React.FC<NotEnoughVBucksToastProps> = ({
  message,
  needed,
  toastRef,
  onDismiss,
}) => {
  return (
    <div className="fixed top-[86px] inset-x-0 flex justify-center pointer-events-none z-[130]">
      <AnimatePresence>
        {message && (
          <motion.div
            ref={toastRef}
            data-testid="not-enough-vbucks-notice"
            initial={{ opacity: 0, y: -18, scale: 0.94 }}
            animate={{ opacity: 1, y: 0, scale: 1 }}
            exit={{ opacity: 0, y: -14, scale: 0.95 }}
            transition={{ duration: 0.18 }}
            style={{
              background: 'linear-gradient(135deg, rgba(64, 12, 24, 0.96) 0%, rgba(24, 8, 18, 0.97) 100%)',
              border: '2px solid rgba(255, 78, 98, 0.9)',
              boxShadow: '0 14px 40px rgba(0, 0, 0, 0.72), 0 0 24px rgba(255, 58, 78, 0.45)',
              borderRadius: '8px',
              minWidth: '340px',
              maxWidth: '480px',
            }}
            className="pointer-events-auto px-5 py-3.5 flex items-center justify-between gap-4"
          >
            <div className="flex items-center gap-3">
              <div className="p-1.5 rounded-full bg-rose-500/20 border border-rose-400/50">
                <VBucksIcon size={26} />
              </div>
              <div>
                <div className="fn-display text-lg font-black tracking-wide text-rose-300 leading-tight">
                  NOT ENOUGH V-BUCKS
                </div>
                <div className="text-xs text-rose-100/90 font-medium">
                  {message} {needed > 0 ? `(Need ${needed.toLocaleString('en-US')} more V-Bucks)` : ''}
                </div>
              </div>
            </div>
            <button
              type="button"
              onClick={onDismiss}
              className="fn-display px-3 py-1.5 rounded bg-white/15 hover:bg-white/25 text-xs font-bold tracking-wider text-white cursor-pointer"
            >
              OK
            </button>
          </motion.div>
        )}
      </AnimatePresence>
    </div>
  );
};
