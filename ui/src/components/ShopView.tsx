import React, { useEffect, useRef, useState } from 'react';
import { motion } from 'framer-motion';
import { Check, Clock } from 'lucide-react';
import { SHOP_CATEGORIES, SHOP_ITEMS } from '../data/shopItems';
import { HudAlignment, ShopCategory, ShopItem } from '../types/shop';
import { CosmeticArt } from './CosmeticArt';
import { VBucksIcon } from './VBucksIcon';

interface ShopViewProps {
  ownedIds: Set<string>;
  hudScale: number;
  alignment: HudAlignment;
  onSelectPlay: () => void;
  onSelectItem: (item: ShopItem) => void;
}

const NAV_TABS = ['PLAY', 'LOCKER', 'SHOP', 'PASSES', 'QUESTS', 'COMPETE', 'CAREER'] as const;

function formatCountdown(totalSeconds: number): string {
  const s = Math.max(0, totalSeconds);
  const hrs = Math.floor(s / 3600);
  const mins = Math.floor((s % 3600) / 60);
  const secs = s % 60;
  return [hrs, mins, secs].map((v) => String(v).padStart(2, '0')).join(':');
}

export const ShopView: React.FC<ShopViewProps> = ({
  ownedIds,
  hudScale,
  alignment,
  onSelectPlay,
  onSelectItem,
}) => {
  // Starts at 23:59:59 ticking live every second
  const [secondsLeft, setSecondsLeft] = useState<number>(23 * 3600 + 59 * 60 + 59);
  const [activeSection, setActiveSection] = useState<ShopCategory>('Featured');
  const mainScrollRef = useRef<HTMLElement>(null);

  useEffect(() => {
    const id = window.setInterval(() => {
      setSecondsLeft((prev) => (prev > 0 ? prev - 1 : 23 * 3600 + 59 * 60 + 59));
    }, 1000);
    return () => window.clearInterval(id);
  }, []);

  const effectiveScale = Math.max(0.65, Math.min(2.2, hudScale * alignment.hudScale));

  const scrollToCategory = (cat: ShopCategory) => {
    setActiveSection(cat);
    const el = document.getElementById(`shop-section-${cat.replace(/\s+/g, '-')}`);
    if (el && typeof el.scrollIntoView === 'function') {
      el.scrollIntoView({ behavior: 'smooth', block: 'start' });
    }
  };

  const handleMainScroll = () => {
    const container = mainScrollRef.current;
    if (!container) return;
    const containerTop = container.getBoundingClientRect().top;
    let current: ShopCategory = SHOP_CATEGORIES[0];
    for (const cat of SHOP_CATEGORIES) {
      const sec = document.getElementById(`shop-section-${cat.replace(/\s+/g, '-')}`);
      if (sec) {
        const offset = sec.getBoundingClientRect().top - containerTop;
        if (offset <= 80) {
          current = cat;
        }
      }
    }
    setActiveSection(current);
  };

  return (
    <motion.div
      data-testid="shop-view"
      initial={{ opacity: 0 }}
      animate={{ opacity: 1 }}
      exit={{ opacity: 0 }}
      transition={{ duration: 0.16 }}
      className="fixed inset-0 flex flex-col text-white"
      style={{
        background:
          'radial-gradient(ellipse at 50% 12%, rgba(28, 72, 158, 0.96) 0%, rgba(10, 21, 52, 0.98) 46%, rgba(4, 8, 20, 0.99) 100%)',
        zIndex: 40,
      }}
    >
      {/* Subtle Fortnite Atmospheric Grid Texture */}
      <div
        aria-hidden="true"
        className="pointer-events-none fixed inset-0 opacity-20"
        style={{
          backgroundImage:
            'linear-gradient(rgba(120, 175, 255, 0.14) 1px, transparent 1px), linear-gradient(90deg, rgba(120, 175, 255, 0.14) 1px, transparent 1px)',
          backgroundSize: '48px 48px',
        }}
      />

      {/* Top Fortnite Navigation Bar */}
      <header
        className="relative z-20 flex items-center shrink-0"
        style={{
          height: `${Math.round(76 * effectiveScale)}px`,
          paddingTop: `${Math.round(6 * effectiveScale)}px`,
        }}
      >
        <nav
          className="flex items-center gap-1.5"
          style={{
            position: 'relative',
            marginLeft: `${Math.round(166 * effectiveScale + alignment.shopTabOffsetX)}px`,
            marginTop: `${alignment.shopTabOffsetY}px`,
            transform: `scale(${effectiveScale})`,
            transformOrigin: 'left center',
          }}
        >
          {NAV_TABS.map((tab) => {
            const isShop = tab === 'SHOP';
            const isPlay = tab === 'PLAY';
            return (
              <button
                key={tab}
                type="button"
                data-testid={`nav-tab-${tab.toLowerCase()}`}
                onClick={() => {
                  if (isPlay) onSelectPlay();
                }}
                className={`fn-display relative px-4 py-1.5 text-[21px] font-extrabold tracking-wider transition-all cursor-pointer ${
                  isShop
                    ? 'text-[#091224]'
                    : isPlay
                      ? 'text-white/90 hover:text-white hover:bg-white/10'
                      : 'text-white/75 hover:text-white hover:bg-white/10'
                }`}
                style={{
                  borderRadius: '6px',
                  transform: isShop ? 'skewX(-7deg)' : undefined,
                  background: isShop ? '#ffffff' : 'transparent',
                  boxShadow: isShop ? '0 0 18px rgba(255, 255, 255, 0.45)' : 'none',
                }}
              >
                <span style={{ display: 'inline-block', transform: isShop ? 'skewX(7deg)' : undefined }}>
                  {tab}
                </span>
              </button>
            );
          })}
        </nav>

        <div
          className="ml-auto flex items-center gap-3"
          style={{
            paddingRight: `${Math.round(330 * effectiveScale - alignment.vbucksOffsetX)}px`,
          }}
        >
          <button
            type="button"
            onClick={onSelectPlay}
            className="fn-display px-3 py-1 rounded bg-white/10 hover:bg-white/20 border border-white/15 text-xs font-bold tracking-wider text-sky-200 cursor-pointer whitespace-nowrap"
          >
            F2 / PLAY TO RETURN
          </button>
        </div>
      </header>

      {/* Main Shop Sub-Header & Content */}
      <div className="relative z-10 flex-1 flex min-h-0 px-8 pb-6 pt-2 gap-6">
        {/* Left Category Rail */}
        <aside className="hidden md:flex flex-col w-48 shrink-0 pt-2 gap-2">
          <div className="mb-3">
            <div className="fn-display text-4xl font-black tracking-wide leading-none text-white drop-shadow">
              ITEM SHOP
            </div>
            <div
              data-testid="shop-reset-timer"
              className="mt-2 inline-flex items-center gap-1.5 px-2.5 py-1 rounded bg-sky-950/75 border border-sky-400/30 text-sky-200 text-xs font-bold tracking-wider"
            >
              <Clock size={13} className="text-yellow-300" />
              <span className="fn-display text-sm">{formatCountdown(secondsLeft)}</span>
            </div>
          </div>

          <div className="flex flex-col gap-1.5">
            {SHOP_CATEGORIES.map((cat) => {
              const active = activeSection === cat;
              return (
                <button
                  key={cat}
                  type="button"
                  onClick={() => scrollToCategory(cat)}
                  className={`fn-display text-left px-3.5 py-2 rounded-md text-lg font-extrabold tracking-wide transition cursor-pointer ${
                    active
                      ? 'bg-white text-slate-950 shadow-md'
                      : 'bg-white/5 hover:bg-white/12 text-slate-200 border border-white/10'
                  }`}
                >
                  {cat}
                </button>
              );
            })}
          </div>
        </aside>

        {/* Scrollable Cosmetic Sections */}
        <main
          ref={mainScrollRef}
          onScroll={handleMainScroll}
          className="fn-scroll flex-1 overflow-y-auto pr-2 space-y-7"
        >
          {/* Mobile/Compact Header when narrow */}
          <div className="flex md:hidden items-center justify-between">
            <span className="fn-display text-3xl font-black">ITEM SHOP</span>
            <span className="fn-display text-sm px-2.5 py-1 rounded bg-sky-950/80 border border-sky-400/30 text-sky-200">
              {formatCountdown(secondsLeft)}
            </span>
          </div>

          {SHOP_CATEGORIES.map((category) => {
            const items = SHOP_ITEMS.filter((item) => item.category === category);
            return (
              <section
                key={category}
                id={`shop-section-${category.replace(/\s+/g, '-')}`}
                className="space-y-3"
              >
                <div className="flex items-center justify-between border-b border-white/15 pb-1.5">
                  <h2 className="fn-display text-2xl font-black tracking-wider text-white">
                    {category}
                  </h2>
                  <span className="fn-display text-xs tracking-widest text-sky-300/80">
                    {items.length} ITEMS
                  </span>
                </div>

                <div className="grid grid-cols-2 sm:grid-cols-3 lg:grid-cols-4 xl:grid-cols-5 gap-4">
                  {items.map((item) => {
                    const isOwned = ownedIds.has(item.id);
                    return (
                      <button
                        key={item.id}
                        type="button"
                        data-testid={`shop-card-${item.id}`}
                        onClick={() => onSelectItem(item)}
                        className={`fn-shop-card rarity-${item.rarity} group relative flex flex-col justify-between rounded-[8px] text-left cursor-pointer ${
                          item.featuredWide ? 'sm:col-span-2' : ''
                        }`}
                        style={{ height: '245px' }}
                      >
                        {/* Top Rarity / Category Tag */}
                        <div className="relative z-10 flex items-center justify-between p-2.5">
                          <span
                            className="fn-display px-2 py-0.5 rounded text-[11px] font-extrabold tracking-wider bg-black/45 text-white/95 border border-white/20"
                          >
                            {item.kind}
                          </span>
                          {isOwned && (
                            <span
                              data-testid={`owned-badge-${item.id}`}
                              className="fn-display inline-flex items-center gap-1 px-2 py-0.5 rounded text-[11px] font-black tracking-wider text-white shadow"
                              style={{
                                background: 'linear-gradient(135deg, #1250a8 0%, #0a2d66 100%)',
                                border: '1px solid rgba(115, 195, 255, 0.7)',
                              }}
                            >
                              <Check size={12} strokeWidth={3} />
                              OWNED
                            </span>
                          )}
                        </div>

                        {/* Center Artwork */}
                        <div className="relative z-10 flex-1 flex items-center justify-center px-3 min-h-0">
                          <CosmeticArt item={item} />
                        </div>

                        {/* Bottom Skewed Nameplate & Price */}
                        <div
                          className="relative z-10 px-3 py-2 flex items-end justify-between gap-2"
                          style={{
                            background:
                              'linear-gradient(180deg, rgba(6, 11, 22, 0.15) 0%, rgba(6, 11, 22, 0.92) 45%, rgba(5, 9, 18, 0.98) 100%)',
                            borderTop: '2px solid var(--rarity-bar)',
                          }}
                        >
                          <div className="min-w-0">
                            <div className="fn-display text-[19px] font-black leading-tight text-white truncate">
                              {item.name}
                            </div>
                            <div className="text-[11px] uppercase tracking-wider text-slate-300/85 truncate">
                              {item.rarity === 'icon' ? 'Icon Series' : item.rarity}
                            </div>
                          </div>

                          {isOwned ? (
                            <div
                              className="fn-display shrink-0 inline-flex items-center gap-1 px-2 py-0.5 rounded text-xs font-black text-sky-100"
                              style={{ background: '#11448f' }}
                            >
                              <Check size={12} strokeWidth={3} />
                              OWNED
                            </div>
                          ) : (
                            <div className="shrink-0 flex items-center gap-1">
                              <VBucksIcon size={17} />
                              <span className="fn-display text-[19px] font-extrabold text-white">
                                {item.price.toLocaleString('en-US')}
                              </span>
                            </div>
                          )}
                        </div>
                      </button>
                    );
                  })}
                </div>
              </section>
            );
          })}
        </main>
      </div>
    </motion.div>
  );
};
