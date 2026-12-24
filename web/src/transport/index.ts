import { GoogleDriveDirectTransport } from './googleDriveDirectTransport'
import { HttpZeroKnowledgeTransport } from './httpZeroKnowledgeTransport'
import type { ITransport } from './types'
import { WebView2Transport, isWebView2Available } from './webView2Transport'

let singleton: ITransport | null = null

export function getTransport(): ITransport {
  if (!singleton) {
    if (isWebView2Available()) {
      singleton = new WebView2Transport()
    } else if (
      typeof window !== 'undefined' &&
      (window.location.pathname.startsWith('/vault') ||
        window.location.pathname.startsWith('/account'))
    ) {
      singleton = new GoogleDriveDirectTransport()
    } else {
      singleton = new HttpZeroKnowledgeTransport()
    }
  }
  return singleton
}
