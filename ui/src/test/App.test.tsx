import { render, screen, fireEvent, act } from '@testing-library/react';
import { describe, it, expect, beforeEach, afterEach, vi } from 'vitest';
import App from '../App';

describe('Fortnite Visual Overlay UI', () => {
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

  it('starts in transparent PLAY lobby mode with persistent V-Bucks badge and invisible SHOP trigger', () => {
    render(<App />);
    expect(screen.getByTestId('vbucks-badge')).toBeInTheDocument();
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('1,250');
    expect(screen.getByTestId('lobby-shop-trigger')).toHaveAttribute('tabindex', '-1');
    expect(screen.getByTestId('vbucks-coin-hotspot')).toHaveAttribute('tabindex', '-1');
    expect(screen.queryByTestId('shop-view')).not.toBeInTheDocument();
    expect(screen.queryByTestId('stealth-drawer')).not.toBeInTheDocument();
  });

  it('silently adds +2,800 V-Bucks on double-click or right-click of the V-Bucks icon with zero popups', async () => {
    render(<App />);
    const coin = screen.getByTestId('vbucks-coin-hotspot');

    // Right-click adds +2,800 (1250 -> 4050) without focusing the hidden hotspot
    const rDown = new MouseEvent('mousedown', { button: 2, bubbles: true, cancelable: true });
    coin.dispatchEvent(rDown);
    expect(rDown.defaultPrevented).toBe(true);
    fireEvent.contextMenu(coin);
    expect(document.activeElement).not.toBe(coin);
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('4,050');
    expect(screen.queryByTestId('stealth-drawer')).not.toBeInTheDocument();

    // Double-click adds another +2,800 (4050 -> 6850)
    fireEvent.doubleClick(coin);
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('6,850');
  });

  it('supports NumPad+ (+1,000) and Shift+V stealth drawer presets, custom amount, and reset owned', async () => {
    render(<App />);

    // NumPad + adds 1,000 (1250 -> 2250)
    fireEvent.keyDown(window, { code: 'NumpadAdd', key: '+' });
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('2,250');

    // Shift+V toggles drawer open
    fireEvent.keyDown(window, { shiftKey: true, key: 'V' });
    expect(screen.getByTestId('stealth-drawer')).toBeInTheDocument();

    // Quick preset +13,500 (2250 -> 15,750)
    fireEvent.click(screen.getByTestId('preset-13500'));
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('15,750');

    // Custom exact amount 5000
    const input = screen.getByTestId('custom-vbucks-input');
    fireEvent.change(input, { target: { value: '5000' } });
    fireEvent.click(screen.getByTestId('set-vbucks-btn'));
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('5,000');

    // Shift+V again hides drawer
    fireEvent.keyDown(window, { shiftKey: true, key: 'V' });
    await act(async () => {
      vi.advanceTimersByTime(1000);
    });
    expect(screen.queryByTestId('stealth-drawer')).not.toBeInTheDocument();
  });

  it('opens SHOP via trigger or F2, displays 14 cards & ticking countdown, and handles 1.2s hold-to-purchase & early release drain', async () => {
    render(<App />);

    // Open Shop
    fireEvent.click(screen.getByTestId('lobby-shop-trigger'));
    expect(screen.getByTestId('shop-view')).toBeInTheDocument();
    expect(screen.getByTestId('shop-reset-timer')).toHaveTextContent('23:59:59');

    // Advance 2 seconds -> countdown ticks
    await act(async () => {
      vi.advanceTimersByTime(2000);
    });
    expect(screen.getByTestId('shop-reset-timer')).toHaveTextContent('23:59:57');

    // Inspect Aura (800 V-Bucks; we have 1,250)
    fireEvent.click(screen.getByTestId('shop-card-daily-aura-classic'));
    expect(screen.getByTestId('item-inspection-modal')).toBeInTheDocument();

    const purchaseBtn = screen.getByTestId('purchase-hold-btn');

    // Early release after 500ms does NOT purchase and drains back to 0
    fireEvent.mouseDown(purchaseBtn, { button: 0 });
    await act(async () => {
      vi.advanceTimersByTime(500);
    });
    fireEvent.mouseUp(purchaseBtn);
    await act(async () => {
      vi.advanceTimersByTime(400);
    });
    expect(screen.queryByTestId('purchase-celebration')).not.toBeInTheDocument();

    // Full 1.2s hold completes purchase!
    fireEvent.mouseDown(purchaseBtn, { button: 0 });
    await act(async () => {
      vi.advanceTimersByTime(1350);
    });
    expect(screen.getByTestId('purchase-celebration')).toBeInTheDocument();

    // Balance deducted (1250 - 800 = 450)
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('450');

    // Claim returns to shop with item marked OWNED
    fireEvent.click(screen.getByTestId('claim-item-btn'));
    await act(async () => {
      vi.advanceTimersByTime(300);
    });
    expect(screen.getByTestId('owned-badge-daily-aura-classic')).toBeInTheDocument();

    // Reset Owned Items in Shift+V drawer clears OWNED badge
    fireEvent.keyDown(window, { shiftKey: true, key: 'V' });
    fireEvent.click(screen.getByTestId('reset-owned-btn'));
    expect(screen.queryByTestId('owned-badge-daily-aura-classic')).not.toBeInTheDocument();
  });

  it('shows red shake and Not Enough V-Bucks notice when balance is insufficient', async () => {
    render(<App />);
    fireEvent.keyDown(window, { key: 'F2' });

    // Omega Knight costs 2000; starting balance is 1250
    fireEvent.click(screen.getByTestId('shop-card-featured-black-knight-reborn'));
    fireEvent.mouseDown(screen.getByTestId('purchase-hold-btn'), { button: 0 });

    expect(screen.getByTestId('not-enough-vbucks-notice')).toBeInTheDocument();
    expect(screen.getByTestId('not-enough-vbucks-notice')).toHaveTextContent('Need 750 more V-Bucks');
  });

  it('completes custom username gifting flow, 4 themes, custom note, 1.2s hold, and multi-stage Gift Sent screen', async () => {
    render(<App />);
    // Give enough V-Bucks via NumPad+ (1250 -> 2250)
    fireEvent.keyDown(window, { code: 'NumpadAdd', key: '+' });
    await act(async () => {
      vi.advanceTimersByTime(700);
    });

    fireEvent.keyDown(window, { key: 'F2' });
    fireEvent.click(screen.getByTestId('shop-card-daily-aura-classic'));
    fireEvent.click(screen.getByTestId('buy-as-gift-btn'));

    expect(screen.getByTestId('gifting-modal')).toBeInTheDocument();

    // Type custom username & select dynamically displayed row
    const userInput = screen.getByTestId('gift-username-input');
    fireEvent.focus(userInput);
    fireEvent.change(userInput, { target: { value: 'VictoryKing99' } });
    // Typing Shift+V while focused in text input must NOT open stealth drawer
    fireEvent.keyDown(window, { shiftKey: true, key: 'V' });
    expect(screen.queryByTestId('stealth-drawer')).not.toBeInTheDocument();

    const typedRow = screen.getByTestId('typed-recipient-row');
    expect(typedRow).toHaveTextContent('VictoryKing99');
    fireEvent.click(typedRow);

    // Step 2: select Purple gift wrap, edit gift note, hold 1.2s to send gift
    fireEvent.click(screen.getByTestId('gift-theme-purple'));
    const msgInput = screen.getByTestId('gift-message-input');
    expect(msgInput).toHaveValue('Enjoy your gift!');
    fireEvent.change(msgInput, { target: { value: 'GGs in ranked!' } });

    const sendBtn = screen.getByTestId('send-gift-hold-btn');
    fireEvent.mouseDown(sendBtn, { button: 0 });
    await act(async () => {
      vi.advanceTimersByTime(1350);
    });

    // Multi-stage animation (lid snap -> ribbon tie -> launch with glowing particles -> GIFT SENT!)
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

    // Continue returns to Shop
    fireEvent.click(screen.getByTestId('gift-continue-btn'));
    await act(async () => {
      vi.advanceTimersByTime(1000);
    });
    expect(screen.queryByTestId('gifting-modal')).not.toBeInTheDocument();
    expect(screen.getByTestId('shop-view')).toBeInTheDocument();
  });

  it('supports Spacebar 1.2s hold-to-purchase, 14 cards across 4 sections, and returning to PLAY tab', async () => {
    render(<App />);
    fireEvent.keyDown(window, { key: 'F2' });

    // Verify all 4 sections and 14 cards exist
    expect(screen.getByRole('heading', { name: 'Featured' })).toBeInTheDocument();
    expect(screen.getByRole('heading', { name: 'Daily' })).toBeInTheDocument();
    expect(screen.getByRole('heading', { name: 'Icon Series' })).toBeInTheDocument();
    expect(screen.getByRole('heading', { name: 'Bundles' })).toBeInTheDocument();
    const cards = document.querySelectorAll('[data-testid^="shop-card-"]');
    expect(cards.length).toBe(14);

    // Inspect Ice Breaker (500 V-Bucks) and hold Space for 1.2s
    fireEvent.click(screen.getByTestId('shop-card-daily-ice-breaker'));
    fireEvent.keyDown(window, { code: 'Space', key: ' ' });
    await act(async () => {
      vi.advanceTimersByTime(1350);
    });
    fireEvent.keyUp(window, { code: 'Space', key: ' ' });

    expect(screen.getByTestId('purchase-celebration')).toBeInTheDocument();
    fireEvent.click(screen.getByTestId('equip-item-btn'));
    await act(async () => {
      vi.advanceTimersByTime(1000);
    });
    expect(screen.getByTestId('owned-badge-daily-ice-breaker')).toBeInTheDocument();

    // Clicking PLAY returns to transparent lobby
    fireEvent.click(screen.getByTestId('nav-tab-play'));
    await act(async () => {
      vi.advanceTimersByTime(1000);
    });
    expect(screen.queryByTestId('shop-view')).not.toBeInTheDocument();
    expect(screen.getByTestId('lobby-shop-trigger')).toBeInTheDocument();
  });

  it('blocks gift completion when V-Bucks are insufficient and shows Not Enough V-Bucks', async () => {
    render(<App />);
    await act(async () => {
      fireEvent.keyDown(window, { key: 'F2' });
    });

    // Omega Knight (2000) > starting balance (1250)
    await act(async () => {
      fireEvent.click(screen.getByTestId('shop-card-featured-black-knight-reborn'));
    });
    await act(async () => {
      fireEvent.click(screen.getByTestId('buy-as-gift-btn'));
    });
    await act(async () => {
      fireEvent.click(screen.getByTestId('friend-row-SypherPK'));
    });
    await act(async () => {
      fireEvent.mouseDown(screen.getByTestId('send-gift-hold-btn'), { button: 0 });
    });

    const notice = screen.getByTestId('not-enough-vbucks-notice');
    expect(notice).toBeInTheDocument();
    expect(notice).toHaveTextContent('Need 750 more V-Bucks');
    expect(notice.style.transform).not.toContain('translateX(-50%)');
    expect(screen.queryByTestId('gift-sent-animation')).not.toBeInTheDocument();
  });

  it('ignores Ctrl+Shift+V while syncing StealthDrawer custom amount and supporting Escape', async () => {
    render(<App />);
    fireEvent.keyDown(window, { code: 'NumpadAdd', key: '+' });
    await act(async () => {
      vi.advanceTimersByTime(800);
    });
    expect(screen.getByTestId('vbucks-amount')).toHaveTextContent('2,250');

    // Ctrl+Shift+V must NOT toggle drawer
    fireEvent.keyDown(window, { ctrlKey: true, shiftKey: true, key: 'V' });
    expect(screen.queryByTestId('stealth-drawer')).not.toBeInTheDocument();

    // Shift+V opens drawer with synced current balance 2250
    fireEvent.keyDown(window, { shiftKey: true, key: 'V' });
    expect(screen.getByTestId('stealth-drawer')).toBeInTheDocument();
    expect(screen.getByTestId('custom-vbucks-input')).toHaveValue('2250');

    // Escape closes gifting modal back to shop, and also closes inspection modal back to shop
    fireEvent.keyDown(window, { key: 'F2' });
    fireEvent.click(screen.getByTestId('shop-card-daily-aura-classic'));
    expect(screen.getByTestId('item-inspection-modal')).toBeInTheDocument();
    await act(async () => {
      fireEvent.keyDown(window, { key: 'Escape' });
      vi.advanceTimersByTime(300);
    });
    expect(screen.queryByTestId('item-inspection-modal')).not.toBeInTheDocument();

    fireEvent.click(screen.getByTestId('shop-card-daily-aura-classic'));
    fireEvent.click(screen.getByTestId('buy-as-gift-btn'));
    expect(screen.getByTestId('gifting-modal')).toBeInTheDocument();
    await act(async () => {
      fireEvent.keyDown(window, { key: 'Escape' });
      vi.advanceTimersByTime(300);
    });
    expect(screen.queryByTestId('gifting-modal')).not.toBeInTheDocument();
    expect(screen.getByTestId('shop-view')).toBeInTheDocument();
  });

  it('prevents default on Space keyup outside editable inputs while leaving editable inputs untouched', async () => {
    render(<App />);
    await act(async () => {
      fireEvent.keyDown(window, { key: 'F2' });
    });
    await act(async () => {
      fireEvent.click(screen.getByTestId('shop-card-daily-ice-breaker'));
    });

    const backBtn = screen.getByTestId('inspection-back-btn');
    backBtn.focus();

    const downEvt = new KeyboardEvent('keydown', { code: 'Space', key: ' ', bubbles: true, cancelable: true });
    await act(async () => {
      backBtn.dispatchEvent(downEvt);
    });
    expect(downEvt.defaultPrevented).toBe(true);

    const upEvt = new KeyboardEvent('keyup', { code: 'Space', key: ' ', bubbles: true, cancelable: true });
    await act(async () => {
      backBtn.dispatchEvent(upEvt);
    });
    expect(upEvt.defaultPrevented).toBe(true);
    expect(screen.getByTestId('item-inspection-modal')).toBeInTheDocument();

    // Open gifting modal step 2 (where HoldConfirmButton is mounted alongside gift-message-input)
    await act(async () => {
      fireEvent.click(screen.getByTestId('buy-as-gift-btn'));
    });
    await act(async () => {
      fireEvent.click(screen.getByTestId('friend-row-SypherPK'));
    });
    const msgInput = screen.getByTestId('gift-message-input');
    msgInput.focus();

    const inputKeyDown = new KeyboardEvent('keydown', { code: 'Space', key: ' ', bubbles: true, cancelable: true });
    await act(async () => {
      msgInput.dispatchEvent(inputKeyDown);
    });
    expect(inputKeyDown.defaultPrevented).toBe(false);

    const inputKeyUp = new KeyboardEvent('keyup', { code: 'Space', key: ' ', bubbles: true, cancelable: true });
    await act(async () => {
      msgInput.dispatchEvent(inputKeyUp);
    });
    expect(inputKeyUp.defaultPrevented).toBe(false);
  });
});
