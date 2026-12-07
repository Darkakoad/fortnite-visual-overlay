import React from 'react';

interface IconProps {
  size?: number;
  className?: string;
}

export const VBucksIcon: React.FC<IconProps> = ({ size = 24, className = '' }) => {
  return (
    <svg
      width={size}
      height={size}
      viewBox="0 0 64 64"
      fill="none"
      xmlns="http://www.w3.org/2000/svg"
      className={className}
      aria-hidden="true"
    >
      <defs>
        <linearGradient id="vb-rim" x1="8" y1="6" x2="56" y2="58" gradientUnits="userSpaceOnUse">
          <stop offset="0%" stopColor="#F5FAFF" />
          <stop offset="45%" stopColor="#A9CEE8" />
          <stop offset="100%" stopColor="#46698A" />
        </linearGradient>
        <linearGradient id="vb-face" x1="12" y1="10" x2="52" y2="54" gradientUnits="userSpaceOnUse">
          <stop offset="0%" stopColor="#4DBBFF" />
          <stop offset="50%" stopColor="#1D64A8" />
          <stop offset="100%" stopColor="#0C2A4D" />
        </linearGradient>
        <linearGradient id="vb-inner" x1="16" y1="14" x2="48" y2="50" gradientUnits="userSpaceOnUse">
          <stop offset="0%" stopColor="#77D4FF" />
          <stop offset="100%" stopColor="#1B5591" />
        </linearGradient>
      </defs>

      {/* Outer Hexagonal Coin */}
      <polygon
        points="32,3 57,17.5 57,46.5 32,61 7,46.5 7,17.5"
        fill="url(#vb-rim)"
        stroke="#081628"
        strokeWidth="2.5"
        strokeLinejoin="round"
      />
      {/* Mid Faceted Hexagon */}
      <polygon
        points="32,8.5 52,20 52,44 32,55.5 12,44 12,20"
        fill="url(#vb-face)"
        stroke="#D8F1FF"
        strokeWidth="1.5"
        strokeLinejoin="round"
      />
      {/* Inner Bevel Ring */}
      <polygon
        points="32,12.5 48.5,22 48.5,42 32,51.5 15.5,42 15.5,22"
        fill="url(#vb-inner)"
        opacity="0.88"
      />
      {/* Top Specular Facet */}
      <polygon
        points="32,8.5 52,20 32,26 12,20"
        fill="#FFFFFF"
        opacity="0.2"
      />
      {/* Bold Fortnite V Glyph */}
      <path
        d="M21 20.5H28.2L32 34.8L35.8 20.5H43L35.6 44.5H28.4L21 20.5Z"
        fill="#FFFFFF"
        stroke="#0B2D52"
        strokeWidth="1.6"
        strokeLinejoin="round"
      />
      {/* Horizontal Dash Bars flanking the V */}
      <rect x="16.5" y="29" width="4.5" height="3.2" rx="0.8" fill="#E6F7FF" />
      <rect x="43" y="29" width="4.5" height="3.2" rx="0.8" fill="#E6F7FF" />
    </svg>
  );
};

export const GiftBoxSvgIcon: React.FC<IconProps> = ({ size = 20, className = '' }) => {
  return (
    <svg
      width={size}
      height={size}
      viewBox="0 0 24 24"
      fill="none"
      xmlns="http://www.w3.org/2000/svg"
      className={className}
      aria-hidden="true"
    >
      <path
        d="M20 12V20C20 20.55 19.55 21 19 21H5C4.45 21 4 20.55 4 20V12"
        stroke="currentColor"
        strokeWidth="2"
        strokeLinecap="round"
        strokeLinejoin="round"
      />
      <rect
        x="2.5"
        y="7.5"
        width="19"
        height="4.5"
        rx="1"
        stroke="currentColor"
        strokeWidth="2"
      />
      <path d="M12 21V7.5" stroke="currentColor" strokeWidth="2" />
      <path
        d="M12 7.5H8.5C7.12 7.5 6 6.38 6 5C6 3.62 7.12 2.5 8.5 2.5C10.45 2.5 12 5.2 12 7.5Z"
        stroke="currentColor"
        strokeWidth="2"
        strokeLinejoin="round"
      />
      <path
        d="M12 7.5H15.5C16.88 7.5 18 6.38 18 5C18 3.62 16.88 2.5 15.5 2.5C13.55 2.5 12 5.2 12 7.5Z"
        stroke="currentColor"
        strokeWidth="2"
        strokeLinejoin="round"
      />
    </svg>
  );
};
