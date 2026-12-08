import React, { useId } from 'react';

interface IconProps {
  size?: number | string;
  className?: string;
}

export const VBucksIcon: React.FC<IconProps> = ({ size = '1.81vh', className = '' }) => {
  const rawId = useId();
  const maskId = `vb-cutout-${rawId.replace(/[^a-zA-Z0-9_-]/g, '')}`;

  return (
    <svg
      width={size}
      height={size}
      viewBox="0 0 100 100"
      fill="none"
      xmlns="http://www.w3.org/2000/svg"
      className={className}
      aria-hidden="true"
    >
      <defs>
        {/* Sleek geometric V cutout matching Fortnite's top-bar V-Bucks emblem */}
        <mask id={maskId}>
          <rect x="0" y="0" width="100" height="100" fill="white" />
          <path
            d="M 28.0 29.0 H 39.8 L 50.0 58.2 L 60.2 29.0 H 72.0 L 55.6 73.5 H 44.4 Z"
            fill="black"
            stroke="black"
            strokeWidth="1.2"
            strokeLinejoin="round"
          />
        </mask>
      </defs>
      <circle
        cx="50"
        cy="50"
        r="48"
        fill="currentColor"
        mask={`url(#${maskId})`}
      />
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
