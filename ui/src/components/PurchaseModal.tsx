import React, { useEffect, useState } from 'react';
import { motion } from 'framer-motion';
import { ArrowLeft, Pencil, ScanText } from 'lucide-react';
import { ActiveCosmeticItem } from '../types/shop';
import { CosmeticArt } from './CosmeticArt';
import { HoldConfirmButton } from './HoldConfirmButton';
import { GiftBoxSvgIcon, VBucksIcon } from './VBucksIcon';

interface PurchaseModalProps {
  item: ActiveCosmeticItem;
  balance: number;
  onUpdateItem: (next: ActiveCosmeticItem) => void;
  onBack: () => void;
  onPurchaseComplete: (item: ActiveCosmeticItem) => void;
  onInsufficientBalance: (item: ActiveCosmeticItem) => void;
  onOpenGift: (item: ActiveCosmeticItem) => void;
  onTextInputFocusChange: (focused: boolean) => void;
}

export const PurchaseModal: React.FC<PurchaseModalProps> = ({
  item,
  balance,
  onUpdateItem,
  onBack,
  onPurchaseComplete,
  onInsufficientBalance,
  onOpenGift,
  onTextInputFocusChange,
}) => {
  const [editing, setEditing] = useState(false);
  const [draftName, setDraftName] = useState(item.name);
  const [draftPrice, setDraftPrice] = useState(String(item.price));

  useEffect(() => {
    setDraftName(item.name);
    setDraftPrice(String(item.price));
  }, [item.name, item.price]);

  useEffect(() => {
    return () => onTextInputFocusChange(false);
  }, [onTextInputFocusChange]);

  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (e.key === 'Escape') {
        e.preventDefault();
        if (editing) {
          onTextInputFocusChange(false);
          setEditing(false);
        } else {
          onBack();
        }
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [editing, onBack, onTextInputFocusChange]);

  const insufficient = balance < item.price;

  const applyEdit = (e: React.FormEvent) => {
    e.preventDefault();
    const parsed = Number.parseInt(draftPrice.replace(/[^0-9]/g, ''), 10);
    onUpdateItem({
      ...item,
      name: draftName.trim() || item.name,
      price: Number.isFinite(parsed) && parsed > 0 ? parsed : item.price,
    });
    onTextInputFocusChange(false);
    setEditing(false);
  };

  return (
    <motion.div
      data-testid="purchase-modal"
      initial={{ opacity: 0 }}
      animate={{ opacity: 1 }}
      exit={{ opacity: 0 }}
      transition={{ duration: 0.14 }}
      className="fixed inset-0 z-50 flex items-center justify-center p-6 text-white"
      style={{
        background: 'rgba(5, 10, 24, 0.78)',
        backdropFilter: 'blur(8px)',
      }}
    >
      <motion.div
        initial={{ scale: 0.94, y: 10 }}
        animate={{ scale: 1, y: 0 }}
        transition={{ type: 'spring', stiffness: 320, damping: 24 }}
        className="w-full max-w-[780px] rounded-2xl border border-sky-300/30 overflow-hidden shadow-[0_30px_90px_rgba(0,0,0,0.85)]"
        style={{
          background:
            'radial-gradient(circle at 28% 35%, rgba(28, 72, 160, 0.96) 0%, rgba(10, 20, 48, 0.98) 56%, rgba(5, 9, 20, 0.99) 100%)',
        }}
      >
        <div className="flex items-center justify-between px-6 py-4 border-b border-white/10 bg-black/25">
          <button
            type="button"
            data-testid="purchase-back-btn"
            onClick={onBack}
            className="fn-display inline-flex items-center gap-2 px-3.5 py-1.5 rounded bg-white/10 hover:bg-white/20 border border-white/15 text-sm font-extrabold tracking-wider cursor-pointer"
          >
            <ArrowLeft size={16} />
            BACK TO FORTNITE (ESC)
          </button>

          <div className="flex items-center gap-2">
            {item.usedOcr && (
              <span className="inline-flex items-center gap-1 px-2.5 py-1 rounded bg-sky-500/20 border border-sky-300/35 text-[11px] font-bold text-sky-200">
                <ScanText size={13} />
                OCR DETECTED
              </span>
            )}
            <button
              type="button"
              data-testid="edit-ocr-btn"
              onClick={() => setEditing((v) => !v)}
              className="inline-flex items-center gap-1 px-2.5 py-1 rounded bg-white/10 hover:bg-white/20 text-[11px] font-bold text-slate-200 cursor-pointer"
            >
              <Pencil size={12} />
              {editing ? 'CLOSE EDIT' : 'EDIT'}
            </button>
          </div>
        </div>

        <div className="p-7 grid grid-cols-1 md:grid-cols-12 gap-7 items-center">
          {/* Item Preview Card */}
          <div className="md:col-span-5 flex justify-center">
            <div
              className={`rarity-${item.rarity} relative w-56 h-56 rounded-2xl border-2 border-white/30 flex items-center justify-center p-5 shadow-2xl`}
            >
              <CosmeticArt item={item} large />
            </div>
          </div>

          {/* Item Details + Hold-to-Purchase */}
          <div className="md:col-span-7 space-y-4">
            {editing ? (
              <form onSubmit={applyEdit} className="space-y-2.5 rounded-lg bg-black/35 p-3.5 border border-white/15">
                <input
                  type="text"
                  data-testid="ocr-edit-name"
                  value={draftName}
                  onFocus={() => onTextInputFocusChange(true)}
                  onBlur={() => onTextInputFocusChange(false)}
                  onChange={(e) => setDraftName(e.target.value)}
                  className="w-full px-3 py-1.5 rounded bg-black/60 border border-white/20 text-white font-bold text-sm"
                  placeholder="Item Name"
                />
                <div className="flex gap-2">
                  <input
                    type="text"
                    data-testid="ocr-edit-price"
                    inputMode="numeric"
                    value={draftPrice}
                    onFocus={() => onTextInputFocusChange(true)}
                    onBlur={() => onTextInputFocusChange(false)}
                    onChange={(e) => setDraftPrice(e.target.value.replace(/[^0-9]/g, ''))}
                    className="flex-1 px-3 py-1.5 rounded bg-black/60 border border-white/20 text-white font-bold text-sm"
                    placeholder="Price"
                  />
                  <button
                    type="submit"
                    className="fn-display px-4 py-1.5 rounded bg-[#f7ff19] text-slate-950 font-black text-xs tracking-wider cursor-pointer"
                  >
                    APPLY
                  </button>
                </div>
              </form>
            ) : (
              <div>
                <div className="fn-display text-xs font-black tracking-widest text-sky-300 mb-1">
                  {item.kind.toUpperCase()}
                </div>
                <h1
                  data-testid="purchase-item-name"
                  className="fn-display fortnite-hud-text text-4xl font-black tracking-wide leading-none text-white"
                >
                  {item.name}
                </h1>
              </div>
            )}

            <div className="flex items-center gap-2.5">
              <VBucksIcon size={30} />
              <span
                data-testid="purchase-item-price"
                className="fn-display fortnite-hud-text text-4xl font-black tracking-wide text-white"
              >
                {item.price.toLocaleString('en-US')}
              </span>
              <span className="text-xs uppercase tracking-wider text-slate-400 font-bold">
                V-Bucks
              </span>
            </div>

            <div className="space-y-3 pt-1">
              <HoldConfirmButton
                testId="purchase-hold-btn"
                label="PURCHASE"
                sublabel="HOLD 1.2S / SPACE"
                holdDurationMs={1200}
                insufficientBalance={insufficient}
                onInsufficientBalance={() => onInsufficientBalance(item)}
                onConfirm={() => onPurchaseComplete(item)}
              />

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
                  <span className="fn-display fortnite-hud-text text-[21px] font-extrabold tracking-wider">
                    BUY AS A GIFT
                  </span>
                </span>
              </button>
            </div>
          </div>
        </div>
      </motion.div>
    </motion.div>
  );
};
