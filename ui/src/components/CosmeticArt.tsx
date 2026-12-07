import React from 'react';
import { ActiveCosmeticItem } from '../types/shop';

interface CosmeticArtProps {
  item: ActiveCosmeticItem;
  large?: boolean;
}

/**
 * Custom crisp SVG Fortnite-styled character, gear, emote, glider, and bundle illustrations.
 * Zero external image dependencies so the single portable EXE renders 100% offline.
 */
export const CosmeticArt: React.FC<CosmeticArtProps> = ({ item, large = false }) => {
  const uid = item.id.replace(/[^a-z0-9]/gi, '');
  const scaleClass = large ? 'w-full h-full max-w-[340px] max-h-[340px]' : 'w-full h-full';

  if (item.kind === 'Pickaxe') {
    const isStar = item.artVariant === 'pickaxe-star';
    return (
      <svg viewBox="0 0 240 240" className={scaleClass} aria-hidden="true">
        <defs>
          <radialGradient id={`glow-${uid}`} cx="50%" cy="45%" r="50%">
            <stop offset="0%" stopColor={item.accentColor} stopOpacity="0.6" />
            <stop offset="100%" stopColor={item.accentColor} stopOpacity="0" />
          </radialGradient>
        </defs>
        <circle cx="120" cy="112" r="88" fill={`url(#glow-${uid})`} />
        <g transform="rotate(-32 120 120)">
          {/* Shaft */}
          <rect x="113" y="56" width="14" height="145" rx="7" fill="#182235" stroke="#8cb6df" strokeWidth="2.5" />
          <rect x="116" y="162" width="8" height="32" rx="4" fill={item.secondaryColor} />
          {/* Head */}
          {isStar ? (
            <>
              <path
                d="M120 26 L133 56 L166 56 L140 76 L150 108 L120 89 L90 108 L100 76 L74 56 L107 56 Z"
                fill={item.secondaryColor}
                stroke="#ffffff"
                strokeWidth="3"
                strokeLinejoin="round"
              />
              <circle cx="120" cy="70" r="13" fill="#ffffff" opacity="0.8" />
            </>
          ) : (
            <>
              <path
                d="M52 68 Q120 42 188 68 L176 86 Q120 68 64 86 Z"
                fill="#c2e4ff"
                stroke="#ffffff"
                strokeWidth="3"
                strokeLinejoin="round"
              />
              <rect x="102" y="54" width="36" height="32" rx="6" fill="#2a3e5c" stroke="#9ac9ff" strokeWidth="2.5" />
            </>
          )}
        </g>
        <circle cx="64" cy="68" r="3" fill="#ffffff" opacity="0.85" />
        <circle cx="176" cy="54" r="4" fill={item.secondaryColor} opacity="0.9" />
      </svg>
    );
  }

  if (item.kind === 'Emote') {
    return (
      <svg viewBox="0 0 240 240" className={scaleClass} aria-hidden="true">
        <defs>
          <radialGradient id={`emglow-${uid}`} cx="50%" cy="50%" r="50%">
            <stop offset="0%" stopColor={item.secondaryColor} stopOpacity="0.55" />
            <stop offset="100%" stopColor={item.accentColor} stopOpacity="0" />
          </radialGradient>
        </defs>
        <circle cx="120" cy="116" r="82" fill={`url(#emglow-${uid})`} />
        {/* Floor neon rings */}
        <ellipse cx="120" cy="196" rx="64" ry="12" fill="none" stroke={item.accentColor} strokeWidth="3" opacity="0.8" />
        <ellipse cx="120" cy="196" rx="44" ry="7" fill="none" stroke="#ffffff" strokeWidth="2" opacity="0.55" />
        {/* Dynamic dancing silhouette */}
        <g fill="#0e172a" stroke="#ffffff" strokeWidth="2.5" strokeLinejoin="round">
          <circle cx="124" cy="56" r="15" fill={item.accentColor} />
          <path d="M108 75 L140 75 L147 125 L100 125 Z" fill="#17284a" />
          {/* Raised groove arms */}
          <path d="M108 82 L76 62 L66 80" fill="none" stroke={item.secondaryColor} strokeWidth="9" strokeLinecap="round" />
          <path d="M140 82 L172 102 L182 82" fill="none" stroke={item.accentColor} strokeWidth="9" strokeLinecap="round" />
          {/* Legs */}
          <path d="M110 125 L94 185" stroke="#e4f2ff" strokeWidth="10" strokeLinecap="round" />
          <path d="M136 125 L156 178" stroke="#e4f2ff" strokeWidth="10" strokeLinecap="round" />
        </g>
        {/* Musical notes */}
        <path d="M56 54 V34 L72 30 V50" stroke="#ffffff" strokeWidth="3" fill="none" strokeLinecap="round" />
        <circle cx="52" cy="55" r="5" fill={item.secondaryColor} />
        <circle cx="68" cy="51" r="5" fill={item.secondaryColor} />
        <path d="M180 62 V42 L196 38 V58" stroke="#ffffff" strokeWidth="3" fill="none" strokeLinecap="round" />
        <circle cx="176" cy="63" r="5" fill={item.accentColor} />
      </svg>
    );
  }

  if (item.kind === 'Glider') {
    return (
      <svg viewBox="0 0 240 240" className={scaleClass} aria-hidden="true">
        <defs>
          <linearGradient id={`wing-${uid}`} x1="0" y1="0" x2="1" y2="1">
            <stop offset="0%" stopColor="#ffffff" />
            <stop offset="50%" stopColor={item.accentColor} />
            <stop offset="100%" stopColor="#122c54" />
          </linearGradient>
        </defs>
        <ellipse cx="120" cy="118" rx="88" ry="42" fill={item.accentColor} opacity="0.22" />
        <g transform="translate(0,-6)">
          <path
            d="M120 72 L24 108 L46 138 L106 116 L120 144 L134 116 L194 138 L216 108 Z"
            fill={`url(#wing-${uid})`}
            stroke="#ffffff"
            strokeWidth="3"
            strokeLinejoin="round"
          />
          <polygon points="120,64 136,108 120,136 104,108" fill="#10203b" stroke="#9be4ff" strokeWidth="2.5" />
          <path d="M84 128 V162 M156 128 V162 M80 162 H160" stroke="#cdeeff" strokeWidth="3.5" strokeLinecap="round" />
        </g>
      </svg>
    );
  }

  if (item.kind === 'Bundle') {
    return (
      <svg viewBox="0 0 240 240" className={scaleClass} aria-hidden="true">
        <defs>
          <radialGradient id={`bglow-${uid}`} cx="50%" cy="48%" r="52%">
            <stop offset="0%" stopColor={item.accentColor} stopOpacity="0.65" />
            <stop offset="100%" stopColor={item.secondaryColor} stopOpacity="0" />
          </radialGradient>
        </defs>
        <circle cx="120" cy="120" r="92" fill={`url(#bglow-${uid})`} />
        {/* Side Gear Preview Left */}
        <g transform="translate(-38, 18) scale(0.75)" opacity="0.9">
          <polygon points="120,38 156,74 142,162 98,162 84,74" fill="#121e36" stroke={item.secondaryColor} strokeWidth="3" />
          <circle cx="120" cy="86" r="16" fill={item.secondaryColor} />
        </g>
        {/* Side Pickaxe Preview Right */}
        <g transform="translate(48, 12) rotate(18 120 120) scale(0.75)" opacity="0.9">
          <rect x="114" y="54" width="12" height="130" rx="5" fill="#1c2a44" stroke="#ffffff" strokeWidth="2.5" />
          <path d="M68 62 L172 62 L152 86 L88 86 Z" fill={item.accentColor} stroke="#ffffff" strokeWidth="2.5" />
        </g>
        {/* Main Hero Character Center */}
        <g>
          <path
            d="M72 206 L84 120 Q92 98 120 98 Q148 98 156 120 L168 206 Z"
            fill="#131c33"
            stroke="#ffffff"
            strokeWidth="3"
          />
          <polygon points="96,112 144,112 134,158 106,158" fill={item.accentColor} opacity="0.9" />
          <circle cx="120" cy="68" r="24" fill="#1b2847" stroke="#ffffff" strokeWidth="3" />
          {/* Visor */}
          <path d="M102 64 Q120 56 138 64 L134 75 Q120 71 106 75 Z" fill={item.secondaryColor} stroke="#ffffff" strokeWidth="1.5" />
          <circle cx="113" cy="67" r="3" fill="#ffffff" />
          <circle cx="127" cy="67" r="3" fill="#ffffff" />
        </g>
      </svg>
    );
  }

  // Outfit variants (Knight, Ninja, Drift, Aura, Icon Astro, Icon Oni)
  const isKnight = item.artVariant === 'knight';
  const isOni = item.artVariant === 'icon-oni';
  const isAstro = item.artVariant === 'icon-astro';
  const isAura = item.artVariant === 'aura';

  return (
    <svg viewBox="0 0 240 240" className={scaleClass} aria-hidden="true">
      <defs>
        <radialGradient id={`char-${uid}`} cx="50%" cy="42%" r="52%">
          <stop offset="0%" stopColor={item.accentColor} stopOpacity="0.65" />
          <stop offset="100%" stopColor={item.secondaryColor} stopOpacity="0" />
        </radialGradient>
        <linearGradient id={`armor-${uid}`} x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor="#26395e" />
          <stop offset="100%" stopColor="#0d1424" />
        </linearGradient>
      </defs>

      <circle cx="120" cy="112" r="90" fill={`url(#char-${uid})`} />

      {/* Pedestal Halo */}
      <ellipse cx="120" cy="206" rx="58" ry="10" fill={item.accentColor} opacity="0.32" />

      {/* Shoulders & Torso */}
      <path
        d="M66 208 L78 122 Q86 96 120 96 Q154 96 162 122 L174 208 Z"
        fill={`url(#armor-${uid})`}
        stroke="#ffffff"
        strokeWidth="2.8"
        strokeLinejoin="round"
      />
      {/* Chest Accent */}
      <path
        d="M95 106 L145 106 L136 162 L120 172 L104 162 Z"
        fill={isAura ? '#1c2a3a' : item.accentColor}
        opacity="0.92"
        stroke="#ffffff"
        strokeWidth="1.5"
      />
      {/* Shoulder Pauldrons */}
      <path d="M68 118 Q84 94 102 106 L94 128 Z" fill={item.secondaryColor} stroke="#ffffff" strokeWidth="2" />
      <path d="M172 118 Q156 94 138 106 L146 128 Z" fill={item.secondaryColor} stroke="#ffffff" strokeWidth="2" />

      {/* Head / Helmet */}
      {isKnight ? (
        <g>
          <path d="M94 54 L120 34 L146 54 L142 90 L120 98 L98 90 Z" fill="#182236" stroke="#ffffff" strokeWidth="2.8" />
          <path d="M100 62 L140 62 L134 74 L106 74 Z" fill={item.secondaryColor} />
          <polygon points="109,66 117,68 109,70" fill="#ffffff" />
          <polygon points="131,66 123,68 131,70" fill="#ffffff" />
        </g>
      ) : isOni ? (
        <g>
          {/* Oni Horns */}
          <path d="M98 48 L82 22 L108 38 Z" fill={item.secondaryColor} stroke="#ffffff" strokeWidth="2" />
          <path d="M142 48 L158 22 L132 38 Z" fill={item.secondaryColor} stroke="#ffffff" strokeWidth="2" />
          <circle cx="120" cy="64" r="24" fill="#152038" stroke="#ffffff" strokeWidth="2.8" />
          <path d="M102 58 Q120 50 138 58 L133 76 L120 82 L107 76 Z" fill={item.secondaryColor} />
          <circle cx="112" cy="64" r="3.5" fill="#ffffff" />
          <circle cx="128" cy="64" r="3.5" fill="#ffffff" />
        </g>
      ) : isAstro ? (
        <g>
          <circle cx="120" cy="64" r="27" fill="#0d1e38" stroke="#ffffff" strokeWidth="3" />
          <ellipse cx="120" cy="64" rx="20" ry="15" fill={item.accentColor} opacity="0.9" />
          <ellipse cx="114" cy="59" rx="8" ry="4" fill="#ffffff" opacity="0.6" />
        </g>
      ) : (
        <g>
          {/* Stylized Hood/Cap/Visor */}
          <circle cx="120" cy="65" r="23" fill="#1d2c4b" stroke="#ffffff" strokeWidth="2.8" />
          <path d="M96 58 Q120 34 144 58 L139 46 Q120 32 101 46 Z" fill={item.secondaryColor} />
          <rect x="103" y="59" width="34" height="11" rx="5" fill={item.accentColor} stroke="#ffffff" strokeWidth="1.5" />
          <circle cx="112" cy="64.5" r="2.5" fill="#ffffff" />
          <circle cx="128" cy="64.5" r="2.5" fill="#ffffff" />
        </g>
      )}

      {/* Sparkle Accent */}
      <path d="M180 48 L183 56 L191 59 L183 62 L180 70 L177 62 L169 59 L177 56 Z" fill="#ffffff" opacity="0.85" />
    </svg>
  );
};
