import React, { useEffect } from 'react';
import { motion } from 'framer-motion';
import { ArrowLeft, Check } from 'lucide-react';
import { ShopItem } from '../types/shop';
import { CosmeticArt } from './CosmeticArt';
import { HoldConfirmButton } from './HoldConfirmButton';
import { GiftBoxSvgIcon, VBucksIcon } from './VBucksIcon';

interface ItemInspectionModalProps {
  item: ShopItem;
  balance: number;
  isOwned: boolean;
  onBack: () => void;
  onPurchaseComplete: (item: ShopItem) => void;
  onInsufficientBalance: (item: ShopItem) => void;
  onOpenGift: (item: ShopItem) => void;
}

const RARITY_BADGE_COLORS: Record<ShopItem['rarity'], { bg: string; border: string; label: string }> = {
  uncommon: { bg: '#2c841a', border: '#6ae443', label: 'UNCOMMON' },
  rare: { bg: '#0c5cb8', border: '#38c7ff', label: 'RARE' },
  epic: { bg: '#6c20be', border: '#c468ff', label: 'EPIC' },
  legendary: { bg: '#b45a0c', border: '#ffb630', label: 'LEGENDARY' },
  icon: { bg: '#097780', border: '#2df2ea', label: 'ICON SERIES' },
};

export const ItemInspectionModal: React.FC<ItemInspectionModalProps> = ({
  item,
  balance,
  isOwned,
  onBack,
  onPurchaseComplete,
  onInsufficientBalance,
  onOpenGift,
}) => {
  const rarityMeta = RARITY_BADGE_COLORS[item.rarity];
  const insufficient = balance < item.price;

  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (e.key === 'Escape') {
        e.preventDefault();
        onBack();
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [onBack]);

  return (
    <motion.div
      data-testid="item-inspection-modal"
      initial={{ opacity: 0 }}
      animate={{ opacity: 1 }}
      exit={{ opacity: 0 }}
      transition={{ duration: 0.16 }}
      className="fixed inset-0 z-50 flex flex-col text-white"
      style={{
        background:
          'radial-gradient(circle at 38% 48%, rgba(28, 72, 160, 0.96) 0%, rgba(10, 20, 48, 0.98) 54%, rgba(4, 8, 18, 0.99) 100%)',
      }}
    >
      {/* Top Bar Back Button */}
      <div className="flex items-center justify-between px-8 pt-6 pb-2">
        <button
          type="button"
          data-testid="inspection-back-btn"
          onClick={onBack}
          className="fn-display inline-flex items-center gap-2 px-4 py-2 rounded-md bg-white/10 hover:bg-white/20 border border-white/20 text-lg font-extrabold tracking-wider cursor-pointer transition"
        >
          <ArrowLeft size={18} />
          BACK TO SHOP
        </button>
      </div>

      {/* Inspection Two-Column Stage */}
      <div className="flex-1 grid grid-cols-1 md:grid-cols-12 items-center px-8 md:px-16 pb-10 gap-8 max-w-[1440px] w-full mx-auto">
        {/* Left Visual Pedestal */}
        <div className="md:col-span-7 flex items-center justify-center relative">
          <motion.div
            initial={{ scale: 0.9, opacity: 0, y: 12 }}
            animate={{ scale: 1, opacity: 1, y: 0 }}
            transition={{ type: 'spring', stiffness: 260, damping: 22 }}
            className={`rarity-${item.rarity} relative w-full max-w-[440px] aspect-square rounded-2xl flex items-center justify-center p-8 border-2 border-white/25 shadow-[0_28px_70px_rgba(0,0,0,0.65)]`}
          >
            <CosmeticArt item={item} large />
            {/* Pedestal Shine */}
            <div
              className="pointer-events-none absolute inset-x-10 bottom-6 h-5 rounded-full blur-md opacity-60"
              style={{ background: item.accentColor }}
            />
          </motion.div>
        </div>

        {/* Right Details & Actions */}
        <motion.div
          initial={{ x: 24, opacity: 0 }}
          animate={{ x: 0, opacity: 1 }}
          transition={{ duration: 0.2 }}
          className="md:col-span-5 flex flex-col justify-center space-y-5"
        >
          <div>
            <div className="flex items-center gap-2 mb-2">
              <span
                className="fn-display px-2.5 py-0.5 rounded text-xs font-black tracking-widest"
                style={{
                  background: rarityMeta.bg,
                  border: `1px solid ${rarityMeta.border}`,
                }}
              >
                {rarityMeta.label} | {item.kind.toUpperCase()}
              </span>
              {item.setLabel && (
                <span className="text-xs font-semibold uppercase tracking-wider text-sky-200/80">
                  {item.setLabel}
                </span>
              )}
            </div>

            <h1 className="fn-display text-5xl font-black tracking-wide leading-none text-white drop-shadow">
              {item.name}
            </h1>
            <p className="mt-3 text-base text-slate-200/90 leading-relaxed font-medium">
              {item.description}
            </p>
          </div>

          {item.bundleIncludes && item.bundleIncludes.length > 0 && (
            <div className="rounded-lg bg-white/6 border border-white/15 p-3.5">
              <div className="fn-display text-sm font-bold tracking-wider text-sky-300 mb-1.5">
                INCLUDES IN BUNDLE
              </div>
              <ul className="grid grid-cols-1 gap-1 text-sm text-slate-200">
                {item.bundleIncludes.map((inc) => (
                  <li key={inc} className="flex items-center gap-2">
                    <span className="w-1.5 h-1.5 rounded-full bg-yellow-300" />
                    <span>{inc}</span>
                  </li>
                ))}
              </ul>
            </div>
          )}

          {/* Price Tag */}
          <div className="flex items-center gap-2.5 pt-1">
            <VBucksIcon size={32} />
            <span className="fn-display text-4xl font-black tracking-wide text-white">
              {item.price.toLocaleString('en-US')}
            </span>
            <span className="text-sm uppercase tracking-wider text-slate-400 font-bold ml-1">
              V-Bucks
            </span>
          </div>

          {/* Stacked Action Buttons */}
          <div className="space-y-3 pt-1">
            {isOwned ? (
              <div
                data-testid="inspection-owned-banner"
                className="fn-skew-btn w-full h-[56px] rounded-[6px] flex items-center justify-center gap-2.5 border-2 border-sky-300/60 text-white"
                style={{ background: 'linear-gradient(135deg, #134fa6 0%, #0b2f68 100%)' }}
              >
                <Check size={22} strokeWidth={3} />
                <span className="fn-display text-2xl font-black tracking-wider">OWNED</span>
              </div>
            ) : (
              <HoldConfirmButton
                testId="purchase-hold-btn"
                label="PURCHASE"
                sublabel="HOLD 1.2S / SPACE"
                holdDurationMs={1200}
                insufficientBalance={insufficient}
                onInsufficientBalance={() => onInsufficientBalance(item)}
                onConfirm={() => onPurchaseComplete(item)}
              />
            )}

            <button
              type="button"
              data-testid="buy-as-gift-btn"
              onClick={() => onOpenGift(item)}
              className="fn-skew-btn w-full h-[50px] rounded-[6px] flex items-center justify-center gap-2.5 text-white border border-sky-300/40 hover:border-white/85 transition cursor-pointer"
              style={{
                background:
                  'linear-gradient(180deg, rgba(24, 62, 124, 0.88) 0%, rgba(12, 34, 74, 0.92) 100%)',
                boxShadow: '0 8px 24px rgba(0, 0, 0, 0.45)',
              }}
            >
              <span className="flex items-center gap-2.5">
                <GiftBoxSvgIcon size={20} />
                <span className="fn-display text-[21px] font-extrabold tracking-wider">
                  BUY AS A GIFT
                </span>
              </span>
            </button>
          </div>
        </motion.div>
      </div>
    </motion.div>
  );
};
