import React, { useEffect, useState } from 'react';
import { motion } from 'framer-motion';
import { ArrowLeft, Check, Search, UserCheck } from 'lucide-react';
import { GIFT_THEMES, SAMPLE_FRIENDS } from '../data/giftConfig';
import { ActiveCosmeticItem, GiftTheme, GiftThemeId } from '../types/shop';
import { CosmeticArt } from './CosmeticArt';
import { HoldConfirmButton } from './HoldConfirmButton';
import { VBucksIcon } from './VBucksIcon';

interface GiftingModalProps {
  item: ActiveCosmeticItem;
  balance: number;
  onClose: () => void;
  onInsufficientBalance: (item: ActiveCosmeticItem) => void;
  onGiftSentComplete: (item: ActiveCosmeticItem, recipient: string) => void;
  onTextInputFocusChange: (focused: boolean) => void;
}

type GiftStep = 'recipient' | 'customize' | 'animating';
type GiftAnimStage = 'lid_snap' | 'ribbon_tie' | 'launch' | 'sent_screen';

const LAUNCH_PARTICLES = Array.from({ length: 20 }, (_, i) => ({
  id: i,
  dx: ((i * 37) % 180) - 90,
  dy: -160 - ((i * 53) % 240),
  delay: (i % 5) * 0.05,
  size: 5 + (i % 4) * 3,
}));

export const GiftingModal: React.FC<GiftingModalProps> = ({
  item,
  balance,
  onClose,
  onInsufficientBalance,
  onGiftSentComplete,
  onTextInputFocusChange,
}) => {
  const [step, setStep] = useState<GiftStep>('recipient');
  const [usernameInput, setUsernameInput] = useState<string>('');
  const [selectedRecipient, setSelectedRecipient] = useState<string>('');
  const [themeId, setThemeId] = useState<GiftThemeId>('red_gold');
  const [giftMessage, setGiftMessage] = useState<string>('Enjoy your gift!');
  const [animStage, setAnimStage] = useState<GiftAnimStage>('lid_snap');

  const activeTheme: GiftTheme =
    GIFT_THEMES.find((t) => t.id === themeId) ?? GIFT_THEMES[0];

  const trimmedInput = usernameInput.trim();
  const insufficient = balance < item.price;

  // Dynamic recipient candidates: typed username first, then matching friends
  const filteredFriends = SAMPLE_FRIENDS.filter((f) =>
    !trimmedInput ? true : f.toLowerCase().includes(trimmedInput.toLowerCase())
  );

  useEffect(() => {
    return () => {
      onTextInputFocusChange(false);
    };
  }, [onTextInputFocusChange]);

  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (e.key !== 'Escape') return;
      if (step === 'animating' && animStage !== 'sent_screen') return;
      e.preventDefault();
      if (step === 'customize') {
        onTextInputFocusChange(false);
        setStep('recipient');
      } else {
        onClose();
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [step, animStage, onClose, onTextInputFocusChange]);

  useEffect(() => {
    if (step !== 'animating') return;

    setAnimStage('lid_snap');
    const t1 = window.setTimeout(() => setAnimStage('ribbon_tie'), 450);
    const t2 = window.setTimeout(() => setAnimStage('launch'), 950);
    const t3 = window.setTimeout(() => setAnimStage('sent_screen'), 1550);

    return () => {
      window.clearTimeout(t1);
      window.clearTimeout(t2);
      window.clearTimeout(t3);
    };
  }, [step]);

  const handleChooseRecipient = (name: string) => {
    if (!name.trim()) return;
    setSelectedRecipient(name.trim());
    onTextInputFocusChange(false);
    setStep('customize');
  };

  const handleConfirmSendGift = () => {
    if (insufficient) {
      onInsufficientBalance(item);
      return;
    }
    onGiftSentComplete(item, selectedRecipient);
    setStep('animating');
  };

  return (
    <motion.div
      data-testid="gifting-modal"
      initial={{ opacity: 0 }}
      animate={{ opacity: 1 }}
      exit={{ opacity: 0 }}
      className="fixed inset-0 z-[80] flex items-center justify-center p-6 text-white"
      style={{
        background: 'rgba(4, 9, 22, 0.88)',
        backdropFilter: 'blur(12px)',
      }}
    >
      {step !== 'animating' ? (
        <motion.div
          initial={{ scale: 0.95, y: 12 }}
          animate={{ scale: 1, y: 0 }}
          className="w-full max-w-[820px] rounded-xl border border-sky-300/30 overflow-hidden shadow-[0_28px_80px_rgba(0,0,0,0.85)]"
          style={{
            background:
              'linear-gradient(160deg, rgba(16, 36, 78, 0.98) 0%, rgba(8, 17, 39, 0.99) 100%)',
          }}
        >
          {/* Modal Header */}
          <div className="flex items-center justify-between px-6 py-4 border-b border-white/12 bg-black/25">
            <div className="flex items-center gap-3">
              <button
                type="button"
                onClick={() => {
                  if (step === 'customize') setStep('recipient');
                  else onClose();
                }}
                className="p-2 rounded bg-white/10 hover:bg-white/20 cursor-pointer"
                aria-label="Back"
              >
                <ArrowLeft size={18} />
              </button>
              <div>
                <div className="fn-display text-2xl font-black tracking-wider leading-none">
                  BUY AS A GIFT
                </div>
                <div className="text-xs text-sky-200/85 font-semibold tracking-wider uppercase">
                  {step === 'recipient'
                    ? 'Step 1 of 2 — Select Recipient'
                    : `Step 2 of 2 — Wrap Gift for ${selectedRecipient}`}
                </div>
              </div>
            </div>

            <div className="flex items-center gap-2 px-3 py-1 rounded bg-black/40 border border-white/15">
              <VBucksIcon size={18} />
              <span className="fn-display text-xl font-black">
                {item.price.toLocaleString('en-US')}
              </span>
            </div>
          </div>

          {step === 'recipient' && (
            <div className="p-6 space-y-4">
              {/* Custom Username Search Input */}
              <div className="relative">
                <Search
                  size={18}
                  className="absolute left-3.5 top-1/2 -translate-y-1/2 text-sky-300"
                />
                <input
                  type="text"
                  data-testid="gift-username-input"
                  value={usernameInput}
                  onFocus={() => onTextInputFocusChange(true)}
                  onBlur={() => onTextInputFocusChange(false)}
                  onChange={(e) => setUsernameInput(e.target.value)}
                  onKeyDown={(e) => {
                    if (e.key === 'Enter' && trimmedInput) {
                      e.preventDefault();
                      handleChooseRecipient(trimmedInput);
                    }
                  }}
                  placeholder="Enter any Epic / Fortnite username..."
                  autoFocus
                  className="w-full pl-10 pr-4 py-3 rounded-lg bg-black/50 border-2 border-sky-400/35 focus:border-[#f7ff19] focus:outline-none text-white text-base font-bold placeholder:text-slate-400"
                />
              </div>

              {/* Selectable Recipient Rows Dynamically Showing Typed Username */}
              <div className="space-y-2 max-h-[300px] overflow-y-auto fn-scroll pr-1">
                {trimmedInput && (
                  <button
                    type="button"
                    data-testid="typed-recipient-row"
                    onClick={() => handleChooseRecipient(trimmedInput)}
                    className="w-full flex items-center justify-between px-4 py-3 rounded-lg bg-sky-500/20 hover:bg-sky-500/35 border-2 border-sky-300/75 transition cursor-pointer"
                  >
                    <div className="flex items-center gap-3">
                      <div className="w-9 h-9 rounded-full bg-yellow-300 text-slate-950 flex items-center justify-center font-black fn-display text-lg">
                        {trimmedInput[0].toUpperCase()}
                      </div>
                      <div className="text-left">
                        <div className="fn-display text-xl font-black tracking-wide text-white leading-tight">
                          {trimmedInput}
                        </div>
                        <div className="text-xs text-sky-200 font-semibold">
                          Epic Games Display Name — Click to Select
                        </div>
                      </div>
                    </div>
                    <span className="fn-display px-3 py-1 rounded bg-[#f7ff19] text-slate-950 text-sm font-black tracking-wider">
                      SELECT
                    </span>
                  </button>
                )}

                {filteredFriends.map((friend) => (
                  <button
                    key={friend}
                    type="button"
                    data-testid={`friend-row-${friend}`}
                    onClick={() => handleChooseRecipient(friend)}
                    className="w-full flex items-center justify-between px-4 py-2.5 rounded-lg bg-white/6 hover:bg-white/15 border border-white/12 transition cursor-pointer"
                  >
                    <div className="flex items-center gap-3">
                      <div className="w-8 h-8 rounded-full bg-sky-800 border border-sky-300/40 flex items-center justify-center">
                        <UserCheck size={15} className="text-sky-200" />
                      </div>
                      <div className="text-left">
                        <div className="fn-display text-lg font-bold tracking-wide text-white">
                          {friend}
                        </div>
                        <div className="text-[11px] text-slate-400">Online — Eligible for Gifting</div>
                      </div>
                    </div>
                    <span className="fn-display text-xs font-bold tracking-wider text-sky-300">
                      SEND GIFT →
                    </span>
                  </button>
                ))}
              </div>
            </div>
          )}

          {step === 'customize' && (
            <div className="p-6 grid grid-cols-1 md:grid-cols-12 gap-6 items-center">
              {/* Live 3D-Style Box Preview */}
              <div className="md:col-span-5 flex flex-col items-center justify-center py-4 rounded-xl bg-black/30 border border-white/10">
                <div
                  data-testid="gift-box-3d-preview"
                  className="relative w-44 h-44 flex items-center justify-center"
                  style={{ perspective: '680px' }}
                >
                  <div
                    className="relative w-32 h-32 transition-transform duration-300"
                    style={{
                      transformStyle: 'preserve-3d',
                      transform: 'rotateX(-18deg) rotateY(-26deg)',
                    }}
                  >
                    {/* Box Front (128x128 cube half = 64px) */}
                    <div
                      className="absolute inset-0 rounded-md border border-white/30"
                      style={{
                        background: activeTheme.boxFront,
                        transform: 'translateZ(64px)',
                        boxShadow: `0 18px 42px ${activeTheme.glow}`,
                      }}
                    >
                      {/* Vertical Ribbon */}
                      <div
                        className="absolute inset-y-0 left-1/2 -translate-x-1/2 w-5"
                        style={{ background: activeTheme.ribbon }}
                      />
                    </div>
                    {/* Box Right Side */}
                    <div
                      className="absolute inset-0 rounded-md border border-white/20"
                      style={{
                        background: activeTheme.boxSide,
                        transform: 'rotateY(90deg) translateZ(64px)',
                      }}
                    >
                      <div
                        className="absolute inset-y-0 left-1/2 -translate-x-1/2 w-5"
                        style={{ background: activeTheme.ribbon, opacity: 0.85 }}
                      />
                    </div>
                    {/* Box Top Face + Slightly Elevated Open Lid */}
                    <div
                      className="absolute inset-0 rounded-md border border-white/40"
                      style={{
                        background: activeTheme.boxTop,
                        transform: 'rotateX(90deg) translateZ(72px)',
                      }}
                    >
                      <div
                        className="absolute inset-x-0 top-1/2 -translate-y-1/2 h-5"
                        style={{ background: activeTheme.ribbonHighlight }}
                      />
                      <div
                        className="absolute inset-y-0 left-1/2 -translate-x-1/2 w-5"
                        style={{ background: activeTheme.ribbonHighlight }}
                      />
                    </div>
                  </div>
                </div>
                <div className="fn-display text-base font-bold tracking-wider text-sky-200 mt-2">
                  {activeTheme.name}
                </div>
              </div>

              {/* Wrap Selector, Message & Hold Confirm */}
              <div className="md:col-span-7 space-y-4">
                <div>
                  <div className="fn-display text-sm font-bold tracking-wider text-slate-300 mb-2">
                    SELECT GIFT WRAP
                  </div>
                  <div className="grid grid-cols-4 gap-2">
                    {GIFT_THEMES.map((theme) => {
                      const active = theme.id === themeId;
                      return (
                        <button
                          key={theme.id}
                          type="button"
                          data-testid={`gift-theme-${theme.id}`}
                          onClick={() => setThemeId(theme.id)}
                          className={`relative h-12 rounded-lg border-2 transition cursor-pointer flex items-center justify-center ${
                            active ? 'border-white scale-105 shadow-lg' : 'border-white/20 opacity-80 hover:opacity-100'
                          }`}
                          style={{
                            background: `linear-gradient(135deg, ${theme.boxTop} 0%, ${theme.boxSide} 100%)`,
                          }}
                          title={theme.name}
                          aria-label={theme.name}
                        >
                          <span
                            className="w-5 h-5 rounded-full border border-white/70"
                            style={{ background: theme.ribbon }}
                          />
                          {active && (
                            <span className="absolute -top-1.5 -right-1.5 w-4 h-4 rounded-full bg-yellow-300 text-slate-950 flex items-center justify-center">
                              <Check size={11} strokeWidth={3} />
                            </span>
                          )}
                        </button>
                      );
                    })}
                  </div>
                </div>

                <div>
                  <label
                    htmlFor="gift-message-input"
                    className="block fn-display text-sm font-bold tracking-wider text-slate-300 mb-1.5"
                  >
                    CUSTOM GIFT NOTE
                  </label>
                  <input
                    id="gift-message-input"
                    data-testid="gift-message-input"
                    type="text"
                    maxLength={80}
                    value={giftMessage}
                    onFocus={() => onTextInputFocusChange(true)}
                    onBlur={() => onTextInputFocusChange(false)}
                    onChange={(e) => setGiftMessage(e.target.value)}
                    className="w-full px-3.5 py-2.5 rounded-lg bg-black/50 border border-white/20 focus:border-yellow-300 focus:outline-none text-white text-sm font-semibold"
                  />
                </div>

                <HoldConfirmButton
                  testId="send-gift-hold-btn"
                  label={`SEND GIFT (${item.price.toLocaleString('en-US')} V-Bucks)`}
                  sublabel="HOLD 1.2S"
                  holdDurationMs={1200}
                  insufficientBalance={insufficient}
                  onInsufficientBalance={() => onInsufficientBalance(item)}
                  onConfirm={handleConfirmSendGift}
                />
              </div>
            </div>
          )}
        </motion.div>
      ) : (
        /* Multi-Stage Gift Sent Animation */
        <div
          data-testid="gift-sent-animation"
          className="relative flex flex-col items-center justify-center w-full h-full"
        >
          {animStage !== 'sent_screen' ? (
            <div className="relative flex flex-col items-center justify-center">
              {/* Glowing Particles During Launch */}
              {(animStage === 'ribbon_tie' || animStage === 'launch') &&
                LAUNCH_PARTICLES.map((p) => (
                  <motion.div
                    key={p.id}
                    data-testid="gift-launch-particle"
                    aria-hidden="true"
                    initial={{ opacity: 0, scale: 0.4, x: 0, y: 12 }}
                    animate={
                      animStage === 'launch'
                        ? {
                            opacity: [0, 1, 0.9, 0],
                            scale: [0.6, 1.3, 0.4],
                            x: p.dx,
                            y: p.dy,
                          }
                        : {
                            opacity: [0, 0.75, 0.25],
                            scale: [0.5, 1, 0.6],
                            x: p.dx * 0.45,
                            y: -28 - (p.id % 4) * 14,
                          }
                    }
                    transition={{ duration: 0.55, delay: p.delay, ease: 'easeOut' }}
                    className="pointer-events-none absolute rounded-full"
                    style={{
                      width: p.size,
                      height: p.size,
                      background: p.id % 2 === 0 ? activeTheme.ribbonHighlight : '#f7ff19',
                      boxShadow: `0 0 14px ${activeTheme.glow}, 0 0 8px #ffffff`,
                    }}
                  />
                ))}

              <motion.div
                animate={
                  animStage === 'launch'
                    ? { y: -420, scale: 0.48, opacity: 0, rotate: 8 }
                    : { y: 0, scale: 1, opacity: 1, rotate: 0 }
                }
                transition={{ duration: 0.55, ease: 'easeIn' }}
                className="relative w-44 h-44 flex items-center justify-center"
              >
                {/* Gift Box Body */}
                <div
                  className="relative w-36 h-32 rounded-lg border-2 border-white/50 shadow-2xl"
                  style={{
                    background: `linear-gradient(160deg, ${activeTheme.boxFront} 0%, ${activeTheme.boxSide} 100%)`,
                    boxShadow: `0 0 48px ${activeTheme.glow}`,
                  }}
                >
                  {/* Vertical Ribbon */}
                  <div
                    className="absolute inset-y-0 left-1/2 -translate-x-1/2 w-6"
                    style={{ background: activeTheme.ribbon }}
                  />

                  {/* Stage 1: Lid Snaps Shut */}
                  <motion.div
                    initial={{ y: -44, rotate: -6 }}
                    animate={{ y: -10, rotate: 0 }}
                    transition={{ type: 'spring', stiffness: 420, damping: 18 }}
                    className="absolute -left-2 -right-2 top-0 h-9 rounded-md border-2 border-white/60"
                    style={{ background: activeTheme.boxTop }}
                  />

                  {/* Stage 2: Ribbon Ties Across Top */}
                  {(animStage === 'ribbon_tie' || animStage === 'launch') && (
                    <>
                      <motion.div
                        initial={{ scaleX: 0 }}
                        animate={{ scaleX: 1 }}
                        transition={{ duration: 0.28 }}
                        className="absolute left-0 right-0 top-1/2 -translate-y-1/2 h-5"
                        style={{ background: activeTheme.ribbonHighlight }}
                      />
                      <motion.div
                        initial={{ scale: 0 }}
                        animate={{ scale: 1.15 }}
                        transition={{ type: 'spring', stiffness: 380, damping: 14 }}
                        className="absolute -top-6 left-1/2 -translate-x-1/2 w-14 h-7 rounded-full border-2 border-white"
                        style={{ background: activeTheme.ribbon }}
                      />
                    </>
                  )}
                </div>
              </motion.div>

              <div className="fn-display fortnite-hud-text text-2xl font-black tracking-widest text-yellow-200 mt-4">
                {animStage === 'lid_snap'
                  ? 'PACKAGING GIFT...'
                  : animStage === 'ribbon_tie'
                    ? 'SEALING RIBBON...'
                    : 'SENDING GIFT...'}
              </div>
            </div>
          ) : (
            /* Stage 4: GIFT SENT! Screen */
            <motion.div
              data-testid="gift-sent-screen"
              initial={{ scale: 0.85, opacity: 0 }}
              animate={{ scale: 1, opacity: 1 }}
              transition={{ type: 'spring', stiffness: 260, damping: 18 }}
              className="text-center max-w-md px-8 py-8 rounded-2xl border-2 border-white/30 shadow-[0_30px_90px_rgba(0,0,0,0.85)]"
              style={{
                background:
                  'radial-gradient(circle at 50% 25%, rgba(28, 78, 175, 0.96) 0%, rgba(10, 22, 52, 0.98) 70%)',
              }}
            >
              <div className="mx-auto w-24 h-24 rounded-xl overflow-hidden border-2 border-white/40 mb-4 flex items-center justify-center bg-black/30">
                <CosmeticArt item={item} />
              </div>

              <h2 className="fn-display fortnite-hud-text text-5xl font-black tracking-wider text-[#f7ff19] drop-shadow">
                GIFT SENT!
              </h2>

              <p
                data-testid="gift-sent-recipient-text"
                className="mt-2 text-lg font-bold text-white"
              >
                Your gift has been sent to <span className="text-yellow-300">{selectedRecipient}</span>
              </p>

              {giftMessage.trim() && (
                <p className="mt-2 text-sm italic text-sky-200/90">
                  &ldquo;{giftMessage.trim()}&rdquo;
                </p>
              )}

              <button
                type="button"
                data-testid="gift-continue-btn"
                onClick={onClose}
                className="fn-skew-btn mt-6 px-10 h-[50px] rounded-md bg-[#f7ff19] hover:bg-[#ffff5e] text-slate-950 border-2 border-white/85 font-black cursor-pointer transition"
              >
                <span className="fn-display fortnite-hud-text text-2xl tracking-wider">CONTINUE</span>
              </button>
            </motion.div>
          )}
        </div>
      )}
    </motion.div>
  );
};
