"""Optional Chromium smoke test. Synthetic states, history and icon stand-ins."""
import os
from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=os.getenv('CHROMIUM'), args=['--no-sandbox'])
    p = browser.new_page(viewport={'width':1140,'height':820})
    p.set_content('<body style="margin:0;font-family:system-ui"><vitodens-overview></vitodens-overview></body>')
    p.add_script_tag(path="dist/esphome-vitodens.js")
    p.evaluate("""() => {
      customElements.define('ha-icon',class extends HTMLElement {
        connectedCallback(){
          const paths = ['M6 17a4 4 0 0 1 1-8 6 6 0 0 1 11 2 3 3 0 0 1 0 6Z M3 3l2 2M10 1v3M1 8h2',
          'M6 14V5a2 2 0 0 1 4 0v9a4 4 0 1 1-4 0M14 9l4 4 4-4',
          'M1 7q3-4 7 0t7 0t8 0M1 12q3-4 7 0t7 0t8 0M1 17q3-4 7 0t7 0t8 0',
          'M12 3a9 9 0 1 1-.1 0M8 7l9 5-9 5Z'];
          this.innerHTML='<svg style="display:block;width:var(--mdc-icon-size,24px)" viewBox="0 0 24 24"><path stroke="currentColor" stroke-width="1.7" fill="none" d="'+paths[['outside','return_temp','flow','pump'].indexOf(this.parentElement.dataset.key)]+'"/></svg>';
        }
      });
      window.card=document.querySelector('vitodens-overview');
      const values={link:'on',mode:'Heizen und Warmwasser',kw:3.72,modulation:21,
        boiler:43.5,tank:51.5,target:42.5,tank_target:52,outside:4.7,return_temp:35.5,
        flow:400,pump:48,gas_h:27,gas_w:5,gas_total:32,electric_today:.412,fault:'off',vito_cycling:'off'};
      const units={kw:'kW',modulation:'%',flow:'L/h',pump:'%'};
      window.cfg={language:'de',entities:Object.fromEntries(Object.keys(values).map(k=>[k,k]))};
      card.setConfig(cfg);
      window.ha={states:Object.fromEntries(Object.entries(values).map(([k,v])=>[k,{state:String(v),last_updated:1,
        attributes:{unit_of_measurement:units[k]|| (k.startsWith('gas')||k.startsWith('electric')?'kWh':'°C')}}])),
        callApi:async()=>['boiler','tank','return_temp'].map((k,j)=>Array.from({length:290},(_,i)=>({
          entity_id:k,last_changed:new Date(Date.now()-(289-i)*300000).toISOString(),
          state:String([40,49,33][j]+[3,1,2][j]*Math.sin(i/23)+Math.sin(i/4)*.5+
          (j==1?-4:7)*Math.exp(-((i%95-22)**2)/35)+Math.cos(i*17)*.25)})))};
      card.hass=ha;
      card.addEventListener('hass-more-info',e=>window.opened=e.detail.entityId)
    }""")
    p.wait_for_selector('.chart')
    for width in [1140, 390, 320, 768, 945]:
        p.set_viewport_size({'width':width,'height':1200})
        if width in (1140,390):
            p.locator('main').screenshot(path='docs/preview.png' if width==1140 else 'docs/mobile.png')
        assert p.evaluate("card.shadowRoot.querySelector('main').scrollWidth <= innerWidth")
    p.locator('[data-key="gas_h"]').click()
    assert p.evaluate('window.opened') == 'gas_h'
    p.evaluate("ha.states.link={state:'unavailable',last_updated:2}; card.hass=ha")
    assert 'Offline' in p.locator('main').inner_text() and '32 kWh' not in p.locator('main').inner_text()
    p.evaluate("card.setConfig({...cfg,language:'en'}); card.hass=ha")
    assert 'Check connection' in p.locator('main').inner_text()
    browser.close()
