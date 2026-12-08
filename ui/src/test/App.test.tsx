import { render, screen, fireEvent, act } from '@testing-library/react';
import { describe, it, expect, beforeEach, afterEach, vi } from 'vitest';
import App from '../App';

describe('Fortnite Infinite Visual Overlay UI', () => {
  beforeEach(() => {
    localStorage.clear();
    vi.useFakeTimers();
    let now = 1000;
    vi.spyOn(performance, 'now').mockImplementation(() => now);
    vi.stubGlobal('requestAnimationFrame', (cb: FrameRequestCallback) => {
      return window.setTimeout(() => {
        now += 16;
        cb(now);
      }, 16);
    });
    vi.stubGlobal('cancelAnimationFrame', (id: number) => {
      window.clearTimeout(id);
    });
  });

  afterEach(() => {
    vi.useRealTimers();
    vi.restoreAllMocks();
    vi.unstubAllGlobals();
  });

  it('starts in transparent passive mode with bare V-Bucks HUD at 55.8%, 4.9% and --hud-font BurbankSmallBlack styling', () => {
    render(<App />);
    const badge = screen.getByTestId('vbucks-badge');
    expect(badge).toBeInTheDocument();
    expect(badge.style.left).toBe('55.8%');
    expect(badge.style.top).toBe('4.9%');
    expect(badge.style.background).toBe('transparent');

    const innerRow = badge.firstElementChild as HTMLElement;
    expect(innerRow.style.background).toBe('transparent');
    expect(innerRow.style.gap).toBe('0.55vh');

    const iconBox = screen.getByTestId('vbucks-icon-box');
    expect(iconBox.style.width).toBe('1.81vh');
    expect(iconBox.style.height).toBe('1.81vh');
    expect(badge.querySelector('mask path')).toBeInTheDocument();
    expect(screen.getByTestId('vbucks-bg-patch')).toBeInTheDocument();

    const textRegion = screen.getByTestId('vbucks-text-region');
    expect(textRegion.style.left).toBe('2.04vh');
    expect(textRegion.style.width).toBe('10.65vh');
    expect(textRegion.style.height).toBe('2.22vh');
    expect(screen.getByTestId('vbucks-bg-patch').style.filter).toBe('');

    const amount = screen.getByTestId('vbucks-amount');
    expect(amount).toHaveClass('vbucks-amount');
    expect(amount).toHaveStyle({
      fontSize: '1.53vh',
      fontWeight: '900',
      letterSpacing: '0.02em',
      lineHeight: '1',
    });
    expect(amount.style.fontFamily).toContain('--hud-font');
    expect(amount.style.transform).toBe('translate(0px, 0px)');
    expect(amount).toHaveTextContent('1,250');

    expect(screen.getByTestId('real-purchase-hitbox')).toBeInTheDocument();
    expect(screen.getByTestId('real-gift-hitbox')).toBeInTheDocument();
    expect(screen.queryByTestId('shop-view')).not.toBeInTheDocument();
    expect(screen.queryByTestId('calibration-overlay')).not.toBeInTheDocument();
  });

  it('silently adds +2,800 V-Bucks on double-click or right-click of the V-Bucks coin without stealing focus', async () => {
    render(<App />);
    const coin = screen.getByTestId('vbucks-coin-hotspot');

    const rightMouseDown = new MouseEvent('mousedown', { bubbles: true, cancelable: true, button: 2 });
    coin.dispatchEvent(rightMouseDown);
    expect(rightMouseDown.defaultPrevented).toBe(true);
    expect(document.activeElement).not.toBe(coin);

    fireEvent.contextMenu(coin);
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('4,050');

    fireEvent.doubleClick(coin);
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('6,850');
  });

  it('supports NumPad+ (+1,000), Shift+V drawer presets/custom amount, and F2 hitbox toggle', async () => {
    render(<App />);

    fireEvent.keyDown(window, { code: 'NumpadAdd', key: '+' });
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('2,250');

    fireEvent.keyDown(window, { shiftKey: true, key: 'V' });
    expect(screen.getByTestId('stealth-drawer')).toBeInTheDocument();

    fireEvent.click(screen.getByTestId('preset-13500'));
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('15,750');

    fireEvent.change(screen.getByTestId('custom-vbucks-input'), { target: { value: '5000' } });
    fireEvent.click(screen.getByTestId('set-vbucks-btn'));
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('5,000');

    // F2 toggles real action hitboxes pause/active
    fireEvent.click(screen.getByTestId('toggle-intercept-btn'));
    expect(screen.queryByTestId('real-purchase-hitbox')).not.toBeInTheDocument();
    fireEvent.keyDown(window, { key: 'F2' });
    expect(screen.getByTestId('real-purchase-hitbox')).toBeInTheDocument();

    fireEvent.keyDown(window, { shiftKey: true, key: 'V' });
    await act(async () => {
      vi.advanceTimersByTime(500);
    });
    expect(screen.queryByTestId('stealth-drawer')).not.toBeInTheDocument();
  });

  it('handles 1.2s hold-to-purchase via hitbox/F3, early release drain, and PurchaseCelebration', async () => {
    render(<App />);
    fireEvent.keyDown(window, { code: 'NumpadAdd', key: '+' });
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('2,250');

    // Click invisible real PURCHASE hitbox
    fireEvent.click(screen.getByTestId('real-purchase-hitbox'));
    expect(screen.getByTestId('purchase-modal')).toBeInTheDocument();

    const purchaseBtn = screen.getByTestId('purchase-hold-btn');
    // Early release drains back
    fireEvent.mouseDown(purchaseBtn, { button: 0 });
    await act(async () => {
      vi.advanceTimersByTime(500);
    });
    fireEvent.mouseUp(purchaseBtn);
    await act(async () => {
      vi.advanceTimersByTime(400);
    });
    expect(screen.queryByTestId('purchase-celebration')).not.toBeInTheDocument();

    // Full 1.2s hold via Space completes purchase
    fireEvent.keyDown(window, { code: 'Space', key: ' ' });
    await act(async () => {
      vi.advanceTimersByTime(1350);
    });
    fireEvent.keyUp(window, { code: 'Space', key: ' ' });

    expect(screen.getByTestId('purchase-celebration')).toBeInTheDocument();
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('750');

    fireEvent.click(screen.getByTestId('claim-item-btn'));
    await act(async () => {
      vi.advanceTimersByTime(300);
    });
    expect(screen.queryByTestId('purchase-celebration')).not.toBeInTheDocument();
  });

  it('shows red shake and Not Enough V-Bucks notice when balance is below item price', async () => {
    render(<App />);
    // Starting balance 1,250 < 1,500
    fireEvent.keyDown(window, { key: 'F3' });
    expect(screen.getByTestId('purchase-modal')).toBeInTheDocument();

    fireEvent.mouseDown(screen.getByTestId('purchase-hold-btn'), { button: 0 });
    expect(screen.getByTestId('not-enough-vbucks-notice')).toBeInTheDocument();
    expect(screen.getByTestId('not-enough-vbucks-notice')).toHaveTextContent('Need 250 more V-Bucks');
  });

  it('completes gifting flow via F4/hitbox with custom username, 4 themes, note, and launch particles', async () => {
    render(<App />);
    fireEvent.keyDown(window, { code: 'NumpadAdd', key: '+' });
    await act(async () => {
      vi.advanceTimersByTime(800);
    });

    fireEvent.click(screen.getByTestId('real-gift-hitbox'));
    expect(screen.getByTestId('gifting-modal')).toBeInTheDocument();

    const userInput = screen.getByTestId('gift-username-input');
    fireEvent.focus(userInput);
    fireEvent.change(userInput, { target: { value: 'VictoryKing99' } });
    fireEvent.keyDown(window, { shiftKey: true, key: 'V' });
    expect(screen.queryByTestId('stealth-drawer')).not.toBeInTheDocument();

    fireEvent.click(screen.getByTestId('typed-recipient-row'));
    fireEvent.click(screen.getByTestId('gift-theme-purple'));
    expect(screen.getByTestId('gift-message-input')).toHaveValue('Enjoy your gift!');

    fireEvent.mouseDown(screen.getByTestId('send-gift-hold-btn'), { button: 0 });
    await act(async () => {
      vi.advanceTimersByTime(1350);
    });

    expect(screen.getByTestId('gift-sent-animation')).toBeInTheDocument();
    await act(async () => {
      vi.advanceTimersByTime(1000);
    });
    expect(document.querySelectorAll('[data-testid="gift-launch-particle"]').length).toBeGreaterThan(0);

    await act(async () => {
      vi.advanceTimersByTime(700);
    });
    expect(screen.getByTestId('gift-sent-screen')).toBeInTheDocument();
    expect(screen.getByTestId('gift-sent-recipient-text')).toHaveTextContent(
      'Your gift has been sent to VictoryKing99'
    );

    fireEvent.click(screen.getByTestId('gift-continue-btn'));
    await act(async () => {
      vi.advanceTimersByTime(300);
    });
    expect(screen.queryByTestId('gifting-modal')).not.toBeInTheDocument();
  });

  it('toggles F9 calibration mode with movable top-22% toolbar, live size sliders, and 1px arrow-key nudging', async () => {
    render(<App />);
    fireEvent.keyDown(window, { key: 'F9' });

    expect(screen.getByTestId('calibration-overlay')).toBeInTheDocument();
    const toolbar = screen.getByTestId('calibration-toolbar');
    expect(toolbar.style.top).toBe('22%');
    expect(toolbar.style.left).toBe('50%');

    // Drag toolbar header handle freely
    const handle = screen.getByTestId('calibration-drag-handle');
    expect(handle.style.cursor).toBe('grab');
    fireEvent.mouseDown(handle, { clientX: 500, clientY: 200 });
    fireEvent.mouseMove(window, { clientX: 620, clientY: 310 });
    fireEvent.mouseUp(window);
    expect(toolbar.style.transform).toContain('120px');
    expect(toolbar.style.transform).toContain('110px');

    expect(screen.getByTestId('calib-frame-vbucks')).toBeInTheDocument();
    expect(screen.getByTestId('calib-frame-purchaseBtn')).toBeInTheDocument();
    expect(screen.getByTestId('calib-frame-giftBtn')).toBeInTheDocument();

    // Live size sliders update VBucksBadge proportions immediately
    fireEvent.change(screen.getByTestId('slider-icon-diameter'), { target: { value: '28' } });
    fireEvent.change(screen.getByTestId('slider-font-size'), { target: { value: '25' } });
    fireEvent.change(screen.getByTestId('slider-icon-gap'), { target: { value: '10' } });
    fireEvent.change(screen.getByTestId('slider-cover-width'), { target: { value: '135' } });
    fireEvent.change(screen.getByTestId('slider-x-position'), { target: { value: '1200' } });
    fireEvent.click(screen.getByTestId('btn-x-left'));
    fireEvent.click(screen.getByTestId('btn-x-right'));
    expect(screen.getByTestId('vbucks-badge').style.left).not.toBe('55.8%');
    expect(screen.getByTestId('vbucks-badge').style.top).toBe('4.9%');

    fireEvent.change(screen.getByTestId('slider-y-position'), { target: { value: '72' } });
    fireEvent.click(screen.getByTestId('btn-y-down'));
    fireEvent.click(screen.getByTestId('btn-y-up'));
    expect(screen.getByTestId('vbucks-badge').style.top).not.toBe('4.9%');

    fireEvent.change(screen.getByTestId('slider-text-x-offset'), { target: { value: '3.5' } });
    fireEvent.change(screen.getByTestId('slider-text-y-offset'), { target: { value: '-2.5' } });
    fireEvent.click(screen.getByTestId('btn-text-x-right'));
    fireEvent.click(screen.getByTestId('btn-text-x-left'));
    expect(screen.getByTestId('vbucks-amount').style.transform).toBe('translate(3.5px, -2.5px)');
    expect(screen.getByTestId('vbucks-icon-box').style.transform).toBe('');

    expect(screen.getByTestId('vbucks-icon-box').style.width).not.toBe('1.81vh');
    expect(screen.getByTestId('vbucks-amount').style.fontSize).not.toBe('1.53vh');
    expect(screen.getByTestId('vbucks-text-region').style.width).not.toBe('10.65vh');

    const initialLeft = screen.getByTestId('calib-frame-vbucks').style.left;
    fireEvent.keyDown(window, { key: 'ArrowRight' });
    const nudgedLeft = screen.getByTestId('calib-frame-vbucks').style.left;
    expect(nudgedLeft).not.toBe(initialLeft);

    fireEvent.click(screen.getByTestId('calibration-reset-btn'));
    expect(screen.getByTestId('calib-frame-vbucks').style.left).toBe('55.8%');
    expect(screen.getByTestId('calib-frame-vbucks').style.top).toBe('4.9%');
    expect(screen.getByTestId('vbucks-icon-box').style.width).toBe('1.81vh');
    expect(screen.getByTestId('vbucks-amount').style.fontSize).toBe('1.53vh');
    expect(screen.getByTestId('vbucks-text-region').style.width).toBe('10.65vh');
    expect(screen.getByTestId('vbucks-amount').style.transform).toBe('translate(0px, 0px)');

    expect(screen.getByTestId('calibration-load-font-btn')).toHaveTextContent('LOAD FONT (.OTF/.TTF)');
    expect(screen.getByTestId('calibration-font-status')).toHaveTextContent('FONT: NOT FOUND');

    fireEvent.keyDown(window, { key: 'F9' });
    expect(screen.queryByTestId('calibration-overlay')).not.toBeInTheDocument();
    expect(screen.getByTestId('vbucks-badge')).toBeInTheDocument();
  });

  it('consumes ocrResult message from WebView2 host into PurchaseModal', async () => {
    let listener: ((e: { data: unknown }) => void) | null = null;
    (window as unknown as { chrome?: unknown }).chrome = {
      webview: {
        postMessage: vi.fn(),
        addEventListener: (_: string, cb: (e: { data: unknown }) => void) => {
          listener = cb;
        },
        removeEventListener: vi.fn(),
      },
    };

    render(<App />);
    expect(listener).not.toBeNull();
    await act(async () => {
      listener!({
        data: {
          type: 'ocrResult',
          action: 'purchase',
          itemName: 'GOJO SATORU',
          price: 1800,
          itemKind: 'Outfit',
          usedOcr: true,
        },
      });
    });

    expect(screen.getByTestId('purchase-item-name')).toHaveTextContent('GOJO SATORU');
    expect(screen.getByTestId('purchase-item-price')).toHaveTextContent('1,800');
    delete (window as unknown as { chrome?: unknown }).chrome;
  });

  it('auto-snaps V-Bucks to right:8.2% top:4.25% in SHOP mode, tracks single vs bundle button Y, and shows yellow PURCHASE cap when funded', async () => {
    let listener: ((e: { data: unknown }) => void) | null = null;
    (window as unknown as { chrome?: unknown }).chrome = {
      webview: {
        postMessage: vi.fn(),
        addEventListener: (_: string, cb: (e: { data: unknown }) => void) => {
          listener = cb;
        },
        removeEventListener: vi.fn(),
      },
    };

    render(<App />);
    expect(listener).not.toBeNull();

    // 1. Enter Shop single-item screen (1,500 V-Bucks vs starting balance 1,250 -> cap hidden)
    await act(async () => {
      listener!({
        data: {
          type: 'screenState',
          screen: 'shop',
          hasActionButtons: true,
          actionBtnTopPct: 74.2,
          itemName: 'AURA',
          price: 1500,
          itemKind: 'Outfit',
        },
      });
    });

    const badge = screen.getByTestId('vbucks-badge');
    expect(badge.style.right).toBe('8.2%');
    expect(badge.style.top).toBe('4.25%');

    const purchaseBtn = screen.getByTestId('real-purchase-hitbox');
    const giftBtn = screen.getByTestId('real-gift-hitbox');
    expect(purchaseBtn.style.left).toBe('4.2%');
    expect(purchaseBtn.style.top).toBe('74.2%');
    expect(purchaseBtn.style.width).toBe('19.1%');
    expect(purchaseBtn.style.height).toBe('5%');
    expect(giftBtn.style.left).toBe('24.8%');
    expect(giftBtn.style.top).toBe('74.2%');
    expect(giftBtn.style.width).toBe('6.3%');
    expect(giftBtn.style.height).toBe('5%');
    expect(screen.queryByTestId('visual-purchase-cap')).not.toBeInTheDocument();

    // 2. Add +1,000 V-Bucks (1,250 -> 2,250 >= 1,500) -> yellow #F7FF19 PURCHASE cap appears
    fireEvent.keyDown(window, { code: 'NumpadAdd', key: '+' });
    expect(screen.getByTestId('visual-purchase-cap')).toHaveTextContent('PURCHASE');
    expect(screen.getByTestId('visual-purchase-cap')).toHaveClass('purchase-btn-label');
    expect(purchaseBtn.style.background).toBe('rgb(247, 255, 25)');
    expect(purchaseBtn.style.fontFamily).toContain('--hud-font');

    // 3. Switch to Bundle (y: 84.3%, price 2,800 > 2,250 -> cap hides again and hitboxes shift to 84.3%)
    await act(async () => {
      listener!({
        data: {
          type: 'screenState',
          screen: 'shop',
          hasActionButtons: true,
          actionBtnTopPct: 84.3,
          itemName: 'PHANTOM BUNDLE',
          price: 2800,
          itemKind: 'Bundle',
        },
      });
    });
    expect(screen.getByTestId('real-purchase-hitbox').style.top).toBe('84.3%');
    expect(screen.getByTestId('real-gift-hitbox').style.top).toBe('84.3%');
    expect(screen.queryByTestId('visual-purchase-cap')).not.toBeInTheDocument();

    // 4. Return to Lobby -> restores 55.8%, 4.9%
    await act(async () => {
      listener!({
        data: {
          type: 'screenState',
          screen: 'lobby',
          hasActionButtons: false,
          actionBtnTopPct: 74.2,
          itemName: '',
          price: 0,
          itemKind: '',
        },
      });
    });
    expect(screen.getByTestId('vbucks-badge').style.left).toBe('55.8%');
    expect(screen.getByTestId('vbucks-badge').style.top).toBe('4.9%');

    delete (window as unknown as { chrome?: unknown }).chrome;
  });

  it('loads FontFace BurbankSmallBlack from fontData message and triggers pickFont from F9 calibration', async () => {
    let listener: ((e: { data: unknown }) => void) | null = null;
    const postMessage = vi.fn();
    (window as unknown as { chrome?: unknown }).chrome = {
      webview: {
        postMessage,
        addEventListener: (_: string, cb: (e: { data: unknown }) => void) => {
          listener = cb;
        },
        removeEventListener: vi.fn(),
      },
    };

    const addSpy = vi.fn();
    (document as unknown as { fonts: { add: (f: unknown) => void } }).fonts = {
      add: addSpy,
    };
    const origFontFace = (globalThis as unknown as { FontFace?: unknown }).FontFace;
    class MockFontFace {
      family: string;
      source: string;
      constructor(family: string, source: string) {
        this.family = family;
        this.source = source;
      }
      load() {
        return Promise.resolve(this);
      }
    }
    vi.stubGlobal('FontFace', MockFontFace);

    render(<App />);
    fireEvent.keyDown(window, { key: 'F9' });
    expect(screen.getByTestId('calibration-font-status')).toHaveTextContent('FONT: NOT FOUND');

    fireEvent.click(screen.getByTestId('calibration-load-font-btn'));
    expect(postMessage).toHaveBeenCalledWith({ type: 'pickFont' });

    await act(async () => {
      listener!({
        data: {
          type: 'fontData',
          loaded: true,
          fileName: 'BurbankSmall-Black.otf',
          dataUri: 'data:font/otf;base64,T1RGMQ==',
        },
      });
      await Promise.resolve();
    });

    expect(addSpy).toHaveBeenCalledTimes(1);
    expect(document.documentElement.style.getPropertyValue('--hud-font')).toBe(
      "'BurbankSmallBlack', sans-serif"
    );
    expect(screen.getByTestId('calibration-font-status')).toHaveTextContent('FONT: LOADED');

    if (origFontFace) {
      vi.stubGlobal('FontFace', origFontFace);
    }
    delete (window as unknown as { chrome?: unknown }).chrome;
  });
});
