import React, { useEffect } from 'react';
import { motion } from 'framer-motion';
import { Sparkles } from 'lucide-react';
import { ActiveCosmeticItem } from '../types/shop';
import { CosmeticArt } from './CosmeticArt';

interface PurchaseCelebrationProps {
  item: ActiveCosmeticItem;
  onClaim: () => void;
}

const PARTICLES = Array.from({ length: 18 }, (_, i) => ({
  id: i,
  x: ((i * 53) % 92) - 46,
  y: ((i * 37) % 70) - 35,
  delay: (i % 6) * 0.12,
  size: 5 + (i % 4) * 3,
}));

export const PurchaseCelebration: React.FC<PurchaseCelebrationProps> = ({ item, onClaim }) => {
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (e.key === 'Escape') {
        e.preventDefault();
        onClaim();
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [onClaim]);

  return (
    <motion.div
      data-testid="purchase-celebration"
      initial={{ opacity: 0 }}
      animate={{ opacity: 1 }}
      exit={{ opacity: 0 }}
      className="fixed inset-0 z-[70] flex flex-col items-center justify-center overflow-hidden text-white"
      style={{
        background:
          'radial-gradient(circle at 50% 45%, rgba(28, 84, 185, 0.97) 0%, rgba(9, 20, 50, 0.99) 55%, rgba(3, 6, 16, 1) 100%)',
      }}
    >
      {/* Rotating Sunbeams */}
      <div
        aria-hidden="true"
        className="animate-sunbeams pointer-events-none absolute w-[150vmax] h-[150vmax] opacity-35"
        style={{
          background:
            'repeating-conic-gradient(from 0deg, rgba(255, 255, 255, 0.24) 0deg 8deg, transparent 8deg 22deg)',
          maskImage: 'radial-gradient(circle, rgba(0,0,0,1) 10%, rgba(0,0,0,0) 62%)',
          WebkitMaskImage: 'radial-gradient(circle, rgba(0,0,0,1) 10%, rgba(0,0,0,0) 62%)',
        }}
      />

      {/* Floating Sparkle Particles */}
      {PARTICLES.map((p) => (
        <motion.div
          key={p.id}
          aria-hidden="true"
          initial={{ opacity: 0, scale: 0.4, x: `${p.x}vw`, y: `${p.y + 8}vh` }}
          animate={{
            opacity: [0, 1, 0.2, 0.9, 0],
            scale: [0.4, 1.15, 0.7, 1.1, 0.4],
            y: [`${p.y + 8}vh`, `${p.y - 12}vh`],
          }}
          transition={{
            duration: 2.6,
            repeat: Infinity,
            delay: p.delay,
            ease: 'easeInOut',
          }}
          className="pointer-events-none absolute rounded-full bg-yellow-200 shadow-[0_0_12px_#fff28f]"
          style={{ width: p.size, height: p.size }}
        />
      ))}

      {/* Banner Header */}
      <motion.div
        initial={{ y: -24, opacity: 0, scale: 0.9 }}
        animate={{ y: 0, opacity: 1, scale: 1 }}
        transition={{ duration: 0.28 }}
        className="relative z-10 text-center mb-5"
      >
        <div className="inline-flex items-center gap-2 px-3 py-1 rounded-full bg-yellow-400/20 border border-yellow-300/60 text-yellow-200 text-xs font-extrabold tracking-widest mb-2">
          <Sparkles size={14} />
          PURCHASED!
        </div>
        <h2 className="fn-display fortnite-hud-text text-6xl font-black tracking-wider text-white drop-shadow-[0_6px_22px_rgba(0,0,0,0.85)]">
          ITEM ACQUIRED
        </h2>
      </motion.div>

      {/* Spring Zoom-In Cosmetic Card */}
      <motion.div
        initial={{ scale: 0.35, opacity: 0, rotate: -4 }}
        animate={{ scale: 1, opacity: 1, rotate: 0 }}
        transition={{ type: 'spring', stiffness: 260, damping: 17 }}
        className={`rarity-${item.rarity} relative z-10 w-[290px] h-[340px] rounded-xl border-4 border-white shadow-[0_24px_72px_rgba(0,0,0,0.8),0_0_55px_rgba(255,255,255,0.4)] flex flex-col justify-between overflow-hidden`}
      >
        <div className="p-3 flex justify-between items-center">
          <span className="fn-display px-2.5 py-0.5 rounded bg-black/50 text-xs font-black tracking-wider">
            {item.kind}
          </span>
          <span className="fn-display px-2.5 py-0.5 rounded bg-yellow-300 text-slate-950 text-xs font-black tracking-wider">
            NEW!
          </span>
        </div>

        <div className="flex-1 flex items-center justify-center px-4 min-h-0">
          <CosmeticArt item={item} large />
        </div>

        <div
          className="px-4 py-3 text-center"
          style={{
            background: 'linear-gradient(180deg, rgba(7,12,24,0.2) 0%, rgba(5,9,19,0.96) 50%)',
            borderTop: '3px solid var(--rarity-bar)',
          }}
        >
          <div className="fn-display fortnite-hud-text text-2xl font-black tracking-wide leading-tight">
            {item.name}
          </div>
          <div className="text-xs uppercase tracking-widest text-sky-200/90 mt-0.5">
            {item.rarity === 'icon' ? 'Icon Series' : item.rarity} {item.kind}
          </div>
        </div>
      </motion.div>

      {/* Action Buttons */}
      <motion.div
        initial={{ y: 20, opacity: 0 }}
        animate={{ y: 0, opacity: 1 }}
        transition={{ delay: 0.25 }}
        className="relative z-10 mt-7 flex items-center gap-4"
      >
        <button
          type="button"
          data-testid="claim-item-btn"
          onClick={onClaim}
          className="fn-skew-btn px-10 h-[52px] rounded-md bg-[#f7ff19] hover:bg-[#ffff5e] text-slate-950 border-2 border-white/85 font-black shadow-[0_8px_28px_rgba(247,255,25,0.45)] cursor-pointer transition"
        >
          <span className="fn-display fortnite-hud-text text-2xl tracking-wider">CLAIM</span>
        </button>
        <button
          type="button"
          data-testid="equip-item-btn"
          onClick={onClaim}
          className="fn-skew-btn px-8 h-[52px] rounded-md bg-white/15 hover:bg-white/25 text-white border-2 border-white/50 font-black cursor-pointer transition"
        >
          <span className="fn-display fortnite-hud-text text-2xl tracking-wider">EQUIP</span>
        </button>
      </motion.div>
    </motion.div>
  );
};
