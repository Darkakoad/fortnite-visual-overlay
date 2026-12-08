import React from 'react';

interface IconProps {
  size?: number;
  className?: string;
}

export const VBucksIcon: React.FC<IconProps> = ({ size = 19, className = '' }) => {
  return (
    <svg
      width={size}
      height={size}
      viewBox="0 0 64 64"
      fill="none"
      xmlns="http://www.w3.org/2000/svg"
      className={className}
      style={{ filter: 'drop-shadow(0 1px 3px rgba(0, 0, 0, 0.55))' }}
      aria-hidden="true"
    >
      {/* Flat pure white circle with bold transparent V cutout via fill-rule="evenodd" */}
      <path
        fillRule="evenodd"
        clipRule="evenodd"
        fill="currentColor"
        d="M32 2 A30 30 0 1 0 32 62 A30 30 0 1 0 32 2 Z M18.5 21 H27.5 L32 35.6 L36.5 21 H45.5 L37.2 46 H26.8 L18.5 21 Z"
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
