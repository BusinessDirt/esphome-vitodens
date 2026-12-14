// Local, read-only overview. No dependencies or network traffic outside HA.
const escapeText = value => String(value).replace(/[&<>"']/g, c =>
  ({"&":"&amp;", "<":"&lt;", ">":"&gt;", '"':"&quot;", "'":"&#39;"})[c]);
const colors = ["#ff976c", "#55ddce", "#a9afff"];
const boiler = `<svg viewBox="0 0 200 200" aria-hidden="true" class="unit">
  <defs>
    <linearGradient id="face" x2=".95" y2=".6">
      <stop stop-color="#fff"/><stop offset="1" stop-color="#c5d0dc"/>
    </linearGradient>
    <linearGradient id="side"><stop stop-color="#8597a9"/><stop offset="1" stop-color="#536577"/></linearGradient>
    <pattern id="grid" width="18" height="10" patternUnits="userSpaceOnUse">
      <path d="M0 5 9 0 18 5 9 10Z" fill="none" stroke="#77c2df" stroke-opacity=".15" stroke-width=".6"/>
    </pattern>
  </defs>
  <rect y="107" width="200" height="93" fill="url(#grid)"/>
  <path d="M94 41V9h25v32" fill="url(#side)"/><ellipse cx="106.5" cy="9" rx="12.5" ry="3" fill="#cad4de"/>
  <g fill="none" stroke-width="5" stroke-linejoin="round">
    <path d="M74 140v24l-60 32" stroke="#ff976c"/><path d="M91 141v29l-49 26" stroke="#55ddce"/>
    <path d="M109 142v30l45 24M126 140v23l61 33" stroke="#748da5"/>
  </g>
  <path d="M54 33 83 21 148 29 125 43Z" fill="#f3f6fa"/>
  <path d="M125 43 148 29V139L125 156Z" fill="url(#side)"/>
  <path d="M54 33 125 43V156L54 143Z" fill="url(#face)"/>
  <g transform="matrix(1 .16 0 1 54 33)">
    <text x="35" y="16" font-family="Arial" font-weight="900" font-size="7" text-anchor="middle" fill="#445261">VIESSMANN</text>
    <rect y="83" width="71" height="22" fill="#1d2732"/><rect x="36" y="87" width="26" height="14" rx="2" fill="#426691"/>
    <path d="M39 90h20m-20 4h11m-11 3h7" stroke="#acdaff"/><circle cx="13" cy="94" r="2" fill="currentColor"/>
  </g></svg>`;

const css = `
:host{display:block;overflow:auto;background:#0d141e;color:#eef4fc;--soft:#a4b5c9;--mint:#55ddce;font:14px/1.45 var(--primary-font-family,system-ui);font-variant-numeric:tabular-nums;container-type:inline-size}
*{box-sizing:border-box}
main{max-width:1260px;margin:auto;padding:clamp(14px,3cqw,40px)}
header,.row,.legend{display:flex;align-items:center;justify-content:space-between;gap:10px}
h1,h2,p{margin:0}h1{font-size:clamp(22px,3cqw,32px);letter-spacing:-.04em}h2{font-size:17px;font-weight:600}
small,.label{color:var(--soft);font-size:13px}
.eyebrow{letter-spacing:.16em;font-size:10px;color:var(--mint);font-weight:700;text-transform:uppercase}
section{display:grid;gap:16px;grid-template-columns:repeat(4,minmax(0,1fr));margin-top:20px}
article,.dial,.metric{border:1px solid #293849;background:#16212f;border-radius:20px;padding:22px;min-width:0}
button{color:inherit;background:none;border:0;padding:0;cursor:pointer;text-align:inherit;font:inherit;border-radius:8px;min-width:0}
button:hover{filter:brightness(1.15);background-color:#223246}button:focus-visible{outline:2px solid var(--mint)}
.pill{display:flex;gap:7px;align-items:center;border-radius:24px;padding:8px 13px;background:#1a3038;font-weight:600;font-size:13px}
i{display:inline-block;width:8px;height:8px;border-radius:50%;background:currentColor}
.hero{grid-column:span 2;display:flex;align-items:center;justify-content:space-between;background:radial-gradient(circle at 75% 48%,#254055,#16212f 65%);overflow:hidden}
.hero strong{display:block;font-size:clamp(30px,4cqw,48px);letter-spacing:-.04em;white-space:nowrap;margin:5px 0}
.unit{width:45%;max-height:210px;flex-shrink:0}.hero p{margin-bottom:20px}
.dial{text-align:center}.dial svg{display:block;max-width:204px;margin:auto;width:100%}
.metric{display:flex;align-items:center;gap:13px;padding:16px}
ha-icon{color:var(--mint);background:#203743;padding:10px;border-radius:14px;box-sizing:content-box}
b{display:block;font-size:21px;font-weight:550;letter-spacing:-.02em}
.plot,.energy{grid-column:span 2}
.legend{justify-content:flex-start;flex-wrap:wrap;margin:12px 0;font-size:12px}
.chart{width:100%;display:block;overflow:visible;margin-top:20px}
.bar{margin:12px 0 18px;height:9px;display:flex;gap:3px;border-radius:6px;overflow:hidden;background:#293849}
.energy .row{width:100%;padding:7px 0}.energy b{font-size:16px}
hr{border:0;border-top:1px solid #314055;margin:9px 0}
.alert{display:block;width:100%;background:#49292b;color:#ffd2bd;margin-top:12px;padding:12px}
@container(max-width:940px){section{grid-template-columns:repeat(2,minmax(0,1fr));gap:12px}.hero{justify-content:space-around}.unit{max-height:170px}.metric,article,.dial{padding:14px}}
@container(max-width:540px){section{gap:9px}.dial,.metric{padding:12px 6px}.metric{gap:6px;justify-content:center}ha-icon{--mdc-icon-size:18px;padding:5px}.metric b{font-size:16px}small,.label,.pill{font-size:11px}h2{font-size:15px}.hero p{font-size:13px}.unit{width:41%}.legend{gap:7px}.pill{padding:6px 9px}}
`;

class VitodensOverview extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({mode:"open"});
    this.shadowRoot.addEventListener("click", event => {
      const key = event.target.closest("button")?.dataset.key;
      if (key && this.ids[key]) this.dispatchEvent(new CustomEvent("hass-more-info", {
        bubbles:true, composed:true, detail:{entityId:this.ids[key]}
      }));
    });
  }
  setConfig(config) {
    if (!config.entities?.link) throw Error("Missing Vitodens entities");
    this.ids = config.entities;
    this.de = config.language !== "en";
    this.history = undefined;
    this.graph = "";
    this.signature = null;
    this.refresh();
  }
  set hass(value) {
    this.ha = value;
    if (!this.ids) return;
    const signature = Object.values(this.ids).map(id => value.states[id]?.last_updated).join("|");
    if (signature !== this.signature) {
      this.signature = signature;
      this.render();
    }
    if (this.isConnected && !this.timer) this.refresh();
  }
  connectedCallback() { this.refresh(); }
  disconnectedCallback() { clearInterval(this.timer); this.timer = null; }
  refresh() {
    if (!this.ha || !this.ids || !this.isConnected) return;
    clearInterval(this.timer);
    this.loadHistory();
    this.timer = setInterval(() => this.loadHistory(), 300000);
  }
  async loadHistory() {
    const ids = this.ids;
    const now = Date.now(), start = now - 86400000;
    const keys = ["boiler","return_temp","tank"];
    const filter = keys.map(k => ids[k]).join(",");
    try {
      const rows = await this.ha.callApi("GET", "history/period/" + new Date(start).toISOString()
        + "?minimal_response&no_attributes&filter_entity_id=" + encodeURIComponent(filter));
      if (ids !== this.ids) return;
      this.history = keys.map(k => rows.find(r => r[0]?.entity_id === ids[k]) || []);
      this.start = start;
    } catch { if (ids === this.ids) this.history = null; }
    this.graph = this.chart();
    this.render();
  }
  chart() {
    const series = this.history;
    if (!series?.some(s => s.length)) return '<p class="label">' + (this.de ?
      "Kein Verlauf verfügbar" : "No history available") + '</p>';
    let low = Infinity, high = -Infinity;
    for (const row of series) for (const p of row) {
      if (!Number.isFinite(+p.state)) continue;
      low = Math.min(low,+p.state); high = Math.max(high,+p.state);
    }
    if (!Number.isFinite(low)) return "—";
    low = Math.floor(low/5)*5; high = Math.max(low+10, Math.ceil(high/5)*5);
    const y = v => (137-120*(v-low)/(high-low)).toFixed(1);
    const clock = new Intl.DateTimeFormat(this.de?"de-DE":"en-GB",{
      hour:"2-digit",minute:"2-digit",timeZone:this.ha.config?.time_zone});
    // Preserve unavailable intervals instead of drawing across them.
    const paths = series.map((row,i) => {
      let d="", active=false;
      for (const p of row) {
        const x = 43+440*Math.max(0,Math.min(1,(Date.parse(p.last_changed)-this.start)/86400000));
        if (!Number.isFinite(+p.state) || !Number.isFinite(x)) { active=false; continue; }
        d += (active?"L":"M")+x.toFixed(1)+" "+y(+p.state);
        active = true;
      }
      return `<path d="${d}${active?"H483":""}" stroke="${colors[i]}" stroke-width="2.4" fill="none" stroke-linejoin="round"/>`;
    }).join("");
    return `<svg class="chart" viewBox="0 0 510 173" fill="#a4b5c9" font-size="14">${[0,1,2,3,4].map(i =>
      `<path d="M43 ${137-i*30}h440" stroke="#2b394b"/>
      <text y="${142-i*30}">${Math.round(low+i*(high-low)/4)}°</text>
      <text x="${43+110*i}" y="167" text-anchor="middle">${clock.format(this.start+i*21600000)}</text>`).join("")}${paths}</svg>`;
  }
  render() {
    const t = (de,en) => this.de ? de : en;
    const entity = k => this.ha.states[this.ids[k]];
    const state = k => entity(k)?.state;
    const online = state("link") === "on";
    const num = k => online && state(k) && Number.isFinite(+state(k)) ? +state(k) : null;
    const unit = k => escapeText(entity(k)?.attributes.unit_of_measurement ?? "");
    const value = (k,d=1) => num(k) === null ? "—" :
      num(k).toLocaleString(t("de-DE","en-GB"),{maximumFractionDigits:d}) + " " + unit(k);
    const dial = (k,target,name,color) => {
      const current = num(k);
      const celsius = unit(k)==="°F" ? (current-32)*5/9 : current;
      const ratio = Math.min(1,Math.max(0,celsius/100));
      const arc = 'd="M29 135A82 82 0 1 1 171 135" stroke-width="10" stroke-linecap="round" fill="none" pathLength="100"';
      return `<button class="dial" data-key="${k}"><h2>${name}</h2><svg viewBox="0 0 200 155">
        <path ${arc} stroke="#2b394b"/>${ratio?`<path ${arc} stroke="${color}" stroke-dasharray="${ratio*100} 100"/>`:""}
        <text x="100" y="106" text-anchor="middle" fill="#eef4fc" font-size="29" font-weight="600">${value(k)}</text>
        </svg><small>${t("Soll","Target")} · ${value(target)}</small></button>`;
    };
    const metric = (key,icon,name,d=1) => `<button class="metric" data-key="${key}">
      <ha-icon icon="mdi:${icon}"></ha-icon><div><small>${name}</small><b>${value(key,d)}</b></div></button>`;
    const energy = (k,name,color) => `<button class="row" data-key="${k}"><span>
      <i style="color:${color}"></i> &nbsp;${name}</span><b>${value(k,3)}</b></button>`;
    const h = num("gas_h"), w = num("gas_w");
    const split = h !== null && w !== null && unit("gas_h")===unit("gas_w") && h+w>0;
    const validMode = online && state("mode") && !["unknown","unavailable"].includes(state("mode"));
    const focused = this.shadowRoot.activeElement?.dataset.key;
    this.shadowRoot.innerHTML = `<style>${css}</style><main>
      <header><div><div class="eyebrow">Viessmann · Optolink</div><h1>Vitodens 300-W</h1></div>
      <button data-key="link" class="pill" style="color:${online?"var(--mint)":"#ff976c"}"><i></i>${online?"Online":"Offline"}</button></header>
      ${!online?`<button class="alert" data-key="link">${t("Verbindung prüfen · Livewerte fehlen","Check connection · Live data unavailable")}</button>`:""}
      ${state("fault")==="on"?`<button class="alert" data-key="fault">${t("Brennerstörung · Fehlercode am Gerät prüfen","Burner fault · Check code on boiler")}</button>`:""}
      ${online && state("vito_cycling")==="on"?`<button class="alert" data-key="vito_hour">${t("Häufiges Takten","Frequent cycling")} · ${value("vito_hour",0)}</button>`:""}
      <section><article class="hero"><div>
      <button data-key="mode"><p>${validMode?escapeText(state("mode")):"—"}</p></button><br>
      <button data-key="kw"><small>${t("Wärmeleistung ≈","Heat output ≈")}</small><strong>${value("kw",2)}</strong></button>
      <button class="pill" data-key="modulation" style="color:#ffae89">${t("Brenner","Burner")} · ${value("modulation",0)}</button></div>
      ${boiler}</article>
      ${dial("boiler","target",t("Kessel","Boiler"),colors[0])}
      ${dial("tank","tank_target",t("Warmwasser","Hot water"),colors[2])}
      ${metric("outside","weather-partly-cloudy",t("Außen","Outside"))}
      ${metric("return_temp","thermometer-chevron-down",t("Rücklauf ≈","Return ≈"))}
      ${metric("flow","waves",t("Volumenstrom","Flow rate"),0)}
      ${metric("pump","pump",t("Pumpe","Pump"),0)}
      <article class="plot"><div class="row"><h2>${t("Temperaturen","Temperatures")}</h2><small>24 h</small></div>
      <div class="legend">${[t("Kessel","Boiler"),t("Rücklauf ≈","Return ≈"),t("Speicher","Tank")].map((s,i)=>
        `<button data-key="${["boiler","return_temp","tank"][i]}"><i style="color:${colors[i]}"></i> ${s}</button>`).join("")}</div>${this.graph}</article>
      <article class="energy"><div class="row"><h2>${t("Verbrauch","Consumption")}</h2><small>${t("Heute","Today")}</small></div>
      ${energy("gas_total",t("Gas gesamt","Total gas"),"#eef4fc")}
      <div class="bar">${split?`<span style="background:${colors[0]};flex:${h}"></span><span style="background:${colors[2]};flex:${w}"></span>`:""}</div>
      ${energy("gas_h",t("Heizung","Space heating"),colors[0])}
      ${energy("gas_w",t("Warmwasser","Hot water"),colors[2])}<hr>
      ${energy("electric_today",t("Strom","Electricity"),colors[1])}</article></section></main>`;
    if (focused) this.shadowRoot.querySelector('[data-key="'+focused+'"]')?.focus({preventScroll:true});
  }
}
if (!customElements.get("vitodens-overview")) customElements.define("vitodens-overview", VitodensOverview);
