// The radio's address on the Wi-Fi network: given by the router, or fixed.
import { useState } from 'preact/hooks';
import { say } from '../data/act.js';
import { Button, INPUT, Segmented } from './kit.jsx';

const PARTS = [
  ['ip', 'IP address', '192.168.1.40'],
  ['msk', 'Subnet mask', '255.255.255.0'],
  ['gwy', 'Gateway', '192.168.1.1'],
  ['dns', 'DNS server', 'The gateway'],
];

export function IpForm({ stored, set, done }) {
  const [fixed, setFixed] = useState(!!stored.fip);
  const [parts, setParts] = useState(() => Object.fromEntries(PARTS.map(([key]) => [key, (stored.fip && stored[key]) || stored[`n${key}`] || (stored[key] ?? '')])));
  async function save(e) {
    e.preventDefault();
    const fields = fixed ? { fip: 1, ...parts } : { fip: 0 };
    // The radio refuses a set that does not fit together and says why.
    if (await set(fields)) {
      say(fixed ? `The radio is moving to ${parts.ip.trim()}. This page may lose it while it does.` : 'The router gives the address again. This page may lose the radio while it does.');
      done?.();
    }
  }
  return (
    <form onSubmit={save} class="grid gap-4">
      <Segmented label="How the radio gets its address" options={['Auto', 'Fixed']} value={fixed ? 'Fixed' : 'Auto'} onChange={(word) => setFixed(word === 'Fixed')} />
      {fixed &&
        PARTS.map(([key, name, hint]) => (
          <label class="grid gap-1">
            <span class="label">{name}</span>
            <input class={INPUT} value={parts[key]} placeholder={hint} inputMode="decimal" autocomplete="off" spellcheck={false} maxLength={15} onInput={(e) => setParts({ ...parts, [key]: e.currentTarget.value.trim() })} />
          </label>
        ))}
      <Button type="submit" icon="wifi">
        Save
      </Button>
      <p class="text-sm text-muted">A wrong address leaves the radio where this page cannot reach it. Its menu, Connectivity, IP Address, goes back to Auto.</p>
    </form>
  );
}
