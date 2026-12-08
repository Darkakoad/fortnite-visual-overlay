import {
  HitRectsMessage,
  HostIncomingMessage,
  OverlayLayout,
  OverlayMode,
} from '../types/shop';

interface ChromeWebView {
  postMessage: (message: unknown) => void;
  addEventListener: (type: 'message', listener: (event: { data: HostIncomingMessage }) => void) => void;
  removeEventListener: (type: 'message', listener: (event: { data: HostIncomingMessage }) => void) => void;
}

declare global {
  interface Window {
    chrome?: {
      webview?: ChromeWebView;
    };
  }
}

function postToHost(payload: unknown): void {
  const wv = window.chrome?.webview;
  if (wv && typeof wv.postMessage === 'function') {
    wv.postMessage(payload);
  }
}

export const hostBridge = {
  isEmbedded(): boolean {
    return Boolean(window.chrome?.webview);
  },
  notifyReady(): void {
    postToHost({ type: 'ready' });
  },
  notifyModeChanged(mode: OverlayMode): void {
    postToHost({ type: 'modeChanged', mode });
  },
  notifyDrawerState(open: boolean): void {
    postToHost({ type: 'drawerState', open });
  },
  notifyInputFocus(textInputFocused: boolean): void {
    postToHost({ type: 'inputFocus', textInputFocused });
  },
  notifyVbucksInteraction(): void {
    postToHost({ type: 'vbucksInteraction' });
  },
  notifyHitRects(payload: Omit<HitRectsMessage, 'type'>): void {
    postToHost({ type: 'hitRects', ...payload });
  },
  notifySaveLayout(layout: OverlayLayout): void {
    postToHost({ type: 'saveLayout', ...layout });
  },
  notifyPickFont(): void {
    postToHost({ type: 'pickFont' });
  },
  notifyTriggerAction(action: 'purchase' | 'gift'): void {
    postToHost({ type: 'triggerAction', action });
  },
  subscribe(handler: (msg: HostIncomingMessage) => void): () => void {
    const wv = window.chrome?.webview;
    if (!wv || typeof wv.addEventListener !== 'function') {
      return () => {};
    }
    const listener = (event: { data: HostIncomingMessage }) => {
      if (event && event.data) {
        handler(event.data);
      }
    };
    wv.addEventListener('message', listener);
    return () => {
      wv.removeEventListener('message', listener);
    };
  },
};
