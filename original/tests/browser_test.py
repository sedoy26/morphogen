from pathlib import Path
from playwright.sync_api import sync_playwright
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path='/usr/bin/chromium',headless=True,args=['--no-sandbox','--autoplay-policy=no-user-gesture-required'])
    page=browser.new_page(viewport={'width':1050,'height':1000})
    errs=[];page.on('pageerror',lambda e: errs.append(str(e)))
    page.set_content(Path('MORPHOGEN-0.5.0.html').read_text(),wait_until='domcontentloaded')
    page.wait_for_function('document.querySelectorAll("#macros input").length===4',timeout=8000)
    page.locator('#compose').select_option('3');assert page.locator('#compose').input_value()=='3'
    page.locator('[data-page=GLO]').click();page.locator('#macros select[data-id="25"]').select_option('2');assert page.locator('#compose').input_value()=='0'
    page.locator('#compose').select_option('1')
    page.locator('[data-page=EDIT]').click();assert page.locator('#macros select').count()==1
    
    for w in range(8,12):
        page.locator(f'[data-world="{w}"]').click();page.wait_for_timeout(150)
        assert page.locator('#world').input_value()==str(w)
    page.locator('[data-world="8"]').click();page.wait_for_timeout(300)
    page.locator('#saveScene').click();page.locator('#capture').click();assert 'ARMED' in page.locator('#captureStatus').inner_text()
    page.locator('#cancelCapture').click();page.locator('[data-page=HOME]').click()
    page.screenshot(path='/tmp/morph5/panel.png',full_page=True)
    assert not errs,errs
    print('PASS: browser DOM initialization, pages, worlds, scene save, capture arm/cancel, canvas')
    page.locator('#audio').click();page.wait_for_timeout(1200)
    print('Audio startup:',page.locator('#status').inner_text())
    assert 'Audio active' in page.locator('#status').inner_text()
    page.locator('#play').click();page.wait_for_timeout(600);assert 'RUN' in page.locator('#screenFx').inner_text()
    page.locator('#compose').select_option('2');page.wait_for_timeout(300);assert page.locator('#compose').input_value()=='2'
    page.locator('#loadConvergence').click();page.wait_for_timeout(450);assert page.locator('#focus').input_value()=='3';assert 'CONVERGE' in page.locator('#screenName').inner_text();assert page.locator('#macros input').count()==8
    page.locator('#resolve').hover();page.mouse.down();page.wait_for_timeout(850);assert '%' in page.locator('#coherence').inner_text();page.mouse.up();page.wait_for_timeout(100)
    page.locator('#panic').click();page.wait_for_timeout(200);assert 'STOP' in page.locator('#screenFx').inner_text()
    assert not errs,errs
    print('PASS: browser fallback audio startup, transport, panic; no JS exceptions')
    browser.close()
