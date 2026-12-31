import { Component, Show } from 'solid-js'
import { useConfig } from '~/lib/config'
import { CheckOption, OptionSet } from './templates'

export const TabClient: Component = () => {

  const { client } = useConfig()

  return (
    <div class="space-y-4">

      <p class="text-sm text-neutral-400">*These options work within the Client, restart it to take effect.</p>

      <OptionSet name="Hot Keys">
        <CheckOption
          caption="Enable hot keys"
          message="Allow Pengu to catch these hot keys when you press in the Client to perform functions below."
          checked={client.use_hotkeys()}
          onChange={client.use_hotkeys}
        />
        <div class="space-y-2 ml-8 aria-disabled:opacity-50" aria-disabled={!client.use_hotkeys()}>
          <div class="flex items-center space-x-2">
            <kbd class="px-2 py-0.5 rounded-sm text-xs bg-neutral-500/30">Ctrl Shift R</kbd>
            <p class="text-sm text-neutral-400">Reload the Client</p>
          </div>
          <div class="flex items-center space-x-2">
            <kbd class="px-2 py-0.5 rounded-sm text-xs bg-neutral-500/30">Ctrl Shift Enter</kbd>
            <p class="text-sm text-neutral-400">Restart the UX</p>
          </div>
          <div class="flex items-center space-x-2 aria-disabled:line-through" aria-disabled={!client.use_devtools()}>
            <kbd class="px-2 py-0.5 rounded-sm text-xs bg-neutral-500/30">Ctrl Shift I</kbd>
            <span>/</span>
            <kbd class="px-2 py-0.5 rounded-sm text-xs bg-neutral-500/30">F12</kbd>
            <p class="text-sm text-neutral-400">Open Chrome DevTools</p>
          </div>
        </div>
      </OptionSet>

      <OptionSet name="Tweaks">
        <CheckOption
          caption="Optimized Client"
          message="Enable caching and disable some unnecessary things under the Client. This option does not cause your connection issues."
          checked={client.optimized_client()}
          onChange={client.optimized_client}
        />
        <CheckOption
          caption="Super Potato Mode"
          message="Disable all animations and transitions, also reduce input lag from the Client."
          checked={client.super_potato()}
          onChange={client.super_potato}
        />
        <CheckOption
          caption="Silent Mode"
          message="Suppress all notifications and flashing foreground window when matchmaking found."
          checked={client.silent_mode()}
          onChange={client.silent_mode}
        />
      </OptionSet>

      <Show when={!window.isMac}>
        <OptionSet name="Performance & High-Refresh Fixes">
          <CheckOption
            caption="Fix Windows 10/11 & DirectComposition"
            message="Report the real Windows 10/11 version to CEF and fix child-window creation so DirectComposition, hardware overlays, and zero-copy video stay enabled."
            checked={client.fix_os_version()}
            onChange={client.fix_os_version}
          />
          <CheckOption
            caption="Native Window Dragging"
            message="Replace Riot's custom WH_MOUSE MoveWindow loop with native Windows DWM dragging for smooth high-refresh-rate window movement."
            checked={client.native_window_drag()}
            onChange={client.native_window_drag}
          />
          <CheckOption
            caption="Fix 10ms UI-Thread Stutter"
            message="Eliminate the 10ms busy-spin inside LeagueClientUx's 16ms RiotRemoting timer that freezes the UI thread 60 times per second."
            checked={client.fix_remoting_poll()}
            onChange={client.fix_remoting_poll}
          />
        </OptionSet>
      </Show>

      <OptionSet name="Developer">
        <CheckOption
          caption="Developer Tools"
          message="Allow you to open Chrome DevTools to debug the UX and plugins."
          checked={client.use_devtools()}
          onChange={client.use_devtools}
        />
        <CheckOption
          caption="Insecure Mode"
          message="Disable all web security features like CORS and CSP."
          checked={client.insecure_mode()}
          onChange={client.insecure_mode}
        />
        <CheckOption
          caption="RiotClient API"
          message="Allow you to access RiotClient API via 'riotclient' domain."
          checked={client.use_riotclient()}
          onChange={client.use_riotclient}
        />
        <CheckOption
          caption="Allow Proxy"
          message="Allow the UX requests traffic through network proxy."
          checked={client.use_proxy()}
          onChange={client.use_proxy}
        />
      </OptionSet>

    </div>
  )
}