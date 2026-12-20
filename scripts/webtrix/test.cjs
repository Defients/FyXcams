// Text-only QA. Set NODE_PATH to an existing Playwright installation.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict')
const {chromium}=require('playwright')
const {check,render,record,root,hash}=require('./build.cjs')
const log=(test,data)=>console.log(JSON.stringify({test,...data}))
const baseline=process.argv[2]
const routes=new Map([['/',root],['/FyXcams/',root]])
if(baseline)routes.set('/before/',path.resolve(baseline))
const server=require('node:http').createServer((req,res)=>{
  const pathname=new URL(req.url,'http://localhost').pathname
  const key=[...routes.keys()].sort((a,b)=>b.length-a.length).find(k=>pathname.startsWith(k))
  const file=pathname.slice(key.length)||'index.html'
  if(!['index.html','style.css','app.js',...Object.values(record.images).map(i=>'assets/'+i.file)].includes(file))return res.writeHead(404).end()
  const data=fs.readFileSync(path.join(routes.get(key),file))
  const mime={html:'text/html; charset=utf-8',css:'text/css',js:'text/javascript',jpg:'image/jpeg',png:'image/png'}
  res.writeHead(200,{'Content-Type':mime[file.split('.').pop()],'Cache-Control':'public,max-age=60','Content-Length':data.length}).end(data)
})
const widths=[320,360,390,429,430,431,600,759,760,761,820,1024,1366,1440,1920]
async function metrics(page){
  return page.evaluate(()=> {
    const $=s=>document.querySelector(s)
    const box=s=>$(s)?.getBoundingClientRect()
    const issues=[]
    for(const el of document.querySelectorAll('h1,h2,h3,button:not([hidden]),a,code,p,summary,nav,figure,li,figcaption')){
      const rect=el.getBoundingClientRect()
      if(!rect.width||el.closest('details:not([open])')&&el.tagName!=='SUMMARY')continue
      if(rect.left<-.5||rect.right>innerWidth+.5||el.clientWidth && el.scrollWidth>el.clientWidth+1)issues.push(el.tagName+':'+el.textContent.trim().slice(0,22))
    }
    for(const parent of document.querySelectorAll('nav,.actions,.pair,.columns,.hero,.release,.verify,.split,.route')){
      const rects=[...parent.children].map(el=>el.getBoundingClientRect()).filter(r=>r.width)
      rects.forEach((a,i)=>rects.slice(i+1).forEach(b=>{
        if(Math.min(a.right,b.right)>Math.max(a.left,b.left)+1 && Math.min(a.bottom,b.bottom)>Math.max(a.top,b.top)+1)issues.push('overlap '+parent.className)
      }))
    }
    return {width:innerWidth,overflow:document.documentElement.scrollWidth-innerWidth,issues,
      zipY:Math.round(box('a[href$=".zip"]').top),requirementsBottom:Math.round(box('.requirements')?.bottom||0),
      setupY:Math.round(box('#setup')?.top||0),height:document.body.scrollHeight}
  })
}
async function perf(browser,href,profile){
  const context=await browser.newContext({viewport:profile, reducedMotion:'reduce'})
  const page=await context.newPage()
  await page.addInitScript(()=>{
    window.perf={cls:0,lcp:0,blocking:0}
    for(const type of ['layout-shift','largest-contentful-paint','longtask']){
      new PerformanceObserver(list=>list.getEntries().forEach(e=>{
        if(type==='layout-shift'&&!e.hadRecentInput)perf.cls+=e.value
        if(type==='largest-contentful-paint')perf.lcp=e.startTime
        if(type==='longtask')perf.blocking+=Math.max(0,e.duration-50)
      })).observe({type,buffered:true})
    }
  })
  await page.goto(href)
  const read=async()=>{
    await page.waitForTimeout(430)
    const m=await metrics(page)
    await page.evaluate(async()=>{for(const img of document.images)if(img.src){img.scrollIntoView();await img.decode()}})
    await page.waitForTimeout(170)
    const result=await page.evaluate(()=>{
      const entries=[...performance.getEntriesByType('navigation'),...performance.getEntriesByType('resource')]
      return {...perf,requests:entries.length,bytes:entries.reduce((t,e)=>t+e.transferSize,0),resources:entries.map(e=>e.name.split('/').pop())}
    })
    return {...m,...result}
  }
  const cold=await read()
  await page.evaluate(()=>window.scrollTo(0,0))
  await page.reload()
  const warm=await read()
  await context.close()
  return {cold,warm}
}
async function run(channel,origin){
  const browser=await chromium.launch({channel,headless:true})
  try{
    log('environment',{channel,version:browser.version(),date:new Date().toISOString()})
    const errors=[]
    const page=await browser.newPage({reducedMotion:'reduce'})
    page.setDefaultTimeout(3500)
    page.on('pageerror',e=>errors.push(e.message))
    page.on('console',m=>{if(m.type()==='error')errors.push(m.text())})
    page.on('request',r=>{if(!r.url().startsWith(origin))errors.push(r.url())})
    await page.goto(origin+'/FyXcams/')
    const integrity=await page.evaluate(()=>{
      const ids=[...document.querySelectorAll('[id]')].map(e=>e.id)
      return {unique:new Set(ids).size===ids.length,headings:document.querySelectorAll('h1').length,
        missing:[...document.querySelectorAll('a[href^="#"]')].filter(a=>!document.getElementById(a.hash.slice(1))).length,
        badCase:[...document.querySelectorAll('a, .label, h1,h2,h3')].filter(e=>e.textContent.includes('FyXcams')&&getComputedStyle(e).textTransform!=='none').length}
    })
    assert.deepEqual(integrity,{unique:true,headings:1,missing:0,badCase:0})
    for(const a of await page.locator('a[href$=".zip"]').all()) assert.equal(await a.getAttribute('href'),record.zip)
    assert.equal(await page.locator('#digest').textContent(),record.sha256)
    for(const id of ['studio','signal','deploy','portable']){
      await page.goto(origin+'/FyXcams/#'+id)
      await page.reload()
      assert.ok(await page.locator('#'+id).isVisible())
    }
    await page.goto(origin+'/')
    await page.evaluate(()=>document.querySelectorAll('details').forEach(e=>e.open=true))
    if(process.env.AXE_PATH){
      await page.addScriptTag({path:process.env.AXE_PATH})
      for(const width of [390,1366]){
        await page.setViewportSize({width,height:844})
        const audit=await page.evaluate(async()=>{
          const result=await axe.run(document,{runOnly:{type:'tag',values:['wcag2a','wcag2aa','wcag21a','wcag21aa','wcag22aa']}})
          return {version:axe.version,passed:result.passes.length,review:result.incomplete.map(r=>r.id),
            failures:result.violations.map(v=>[v.id,v.impact,v.nodes.map(n=>n.target)])}
        })
        log('accessibility',{width,...audit})
        if(audit.failures.length)process.exitCode=1
      }
    }
    for(const width of widths.concat([844])){
      await page.setViewportSize({width,height:width===844?390:width===390?844:768})
      const m=await metrics(page)
      log('layout',m)
      assert.ok(!m.overflow&&!m.issues.length)
      if([390,1366].includes(width))assert.ok(m.requirementsBottom<=page.viewportSize().height)
    }
    await page.setViewportSize({width:320,height:640})
    await page.addStyleTag({content:'html{font-size:200%!important}'})
    const zoom=await metrics(page)
    log('200% text at 320',zoom)
    assert.ok(!zoom.overflow&&!zoom.issues.length)
    await page.goto(origin+'/FyXcams/')
    await page.setViewportSize({width:1366,height:768})
    await page.keyboard.press('Tab')
    assert.ok(await page.locator('.skip:focus').count())
    await page.keyboard.press('Enter')
    await page.locator('nav a[href="#setup"]').click()
    await page.goBack()
    assert.ok(page.url().endsWith('#content'))
    await page.emulateMedia({forcedColors:'active',reducedMotion:'reduce'})
    assert.equal(await page.evaluate(()=>document.getAnimations().length),0)
    const latencies=[]
    for(let i=0;i<9;i++){
      const button=page.locator('#sources button').nth(i%3)
      await button.focus()
      const start=Date.now()
      await page.keyboard.press(i%2?'Space':'Enter')
      assert.equal(await button.getAttribute('aria-pressed'),'true')
      assert.equal(await page.locator('[aria-pressed=true]').count(),1)
      assert.equal(await page.locator('#output strong').innerText(),['Display camera','Presentation camera','Face camera'][i%3])
      latencies.push(Date.now()-start)
    }
    log('selector ms',{latencies})
    await page.emulateMedia({forcedColors:'none'})
    for(const [key,i] of [['studio',0],['browse',1]]){
      const link=page.locator('.zoom').nth(i)
      await link.scrollIntoViewIfNeeded()
      await link.locator('img').evaluate(img=>img.decode())
      const dims=await link.locator('img').evaluate(img=>[img.naturalWidth,img.naturalHeight])
      assert.deepEqual(dims,[record.images[key].width,record.images[key].height])
      for(const method of ['Escape','button','outside']){
        await link.focus()
        await page.keyboard.press('Enter')
        const dialog=page.locator('dialog[open]')
        await dialog.waitFor()
        assert.ok(await dialog.locator('button:focus').count())
        assert.equal(await dialog.locator('img').getAttribute('alt'),record.images[key].alt)
        await dialog.locator('img').click()
        await page.keyboard.press('Tab')
        assert.ok(await page.evaluate(()=>document.activeElement===document.body||!!document.activeElement.closest('dialog')))
        if(method==='Escape')await page.keyboard.press('Escape')
        if(method==='button')await dialog.locator('button').click()
        if(method==='outside')await page.mouse.click(2,2)
        await page.waitForFunction(()=>document.activeElement.matches('.zoom'))
        assert.ok(await link.evaluate(el=>el===document.activeElement))
      }
    }
    await page.evaluate(()=>Object.defineProperty(navigator,'clipboard',{configurable:true,value:{writeText:async()=>{throw Error('denied')}}}))
    await page.click('#copy')
    assert.match(await page.innerText('#feedback'),/manually/)
    await page.evaluate(()=>navigator.clipboard.writeText=async t=>window.testCopy=t)
    await page.click('#copy')
    assert.equal(await page.evaluate(()=>window.testCopy),record.sha256)
    assert.deepEqual(errors,[])
    const plain=await browser.newPage({javaScriptEnabled:false})
    await plain.goto(origin+'/FyXcams/')
    assert.equal(await plain.locator('#sources p').count(),3)
    assert.equal(await plain.locator('a[href$=".zip"]').count(),2)
    assert.equal(await plain.locator('.zoom[href]').count(),2)
    await plain.click('#portable summary')
    assert.ok(await plain.locator('#portable[open]').count())
    const touch=await browser.newPage({hasTouch:true,viewport:{width:390,height:844}})
    await touch.addInitScript(()=>HTMLDialogElement.prototype.showModal=undefined)
    await touch.goto(origin+'/')
    await touch.locator('#sources button').last().tap()
    assert.equal(await touch.innerText('#output strong'),'Face camera')
    await touch.locator('.zoom').first().tap()
    await touch.waitForURL('**/assets/'+record.images.studio.file+'*')
    await touch.route('**/assets/*.png*',route=>route.abort())
    await touch.goto(origin+'/')
    await touch.locator('.zoom').first().scrollIntoViewIfNeeded()
    assert.ok(await touch.locator('.zoom img').first().getAttribute('alt'))
    assert.equal(await touch.locator('.primary').first().getAttribute('href'),record.zip)
    // The stationary emblem and both rotating optical tracks are independent.
    const motion=await browser.newPage({viewport:{width:1366,height:768},reducedMotion:'no-preference'})
    await motion.goto(origin+'/')
    const transforms=()=>motion.evaluate(()=>({
      outer:getComputedStyle(document.querySelector('.optic'),'::before').transform,
      inner:getComputedStyle(document.querySelector('.optic-orbit')).transform,
      logo:getComputedStyle(document.querySelector('.lens img')).transform
    }))
    const t0=await transforms()
    await motion.waitForFunction(t=>getComputedStyle(document.querySelector('.optic'),'::before').transform!==t.outer && getComputedStyle(document.querySelector('.optic-orbit')).transform!==t.inner,t0)
    const t1=await transforms()
    assert.equal(t0.logo,t1.logo)
    await motion.getByRole('button',{name:'Pause optical animation'}).click()
    await motion.waitForFunction(()=>getComputedStyle(document.querySelector('.optic'),'::before').animationPlayState==='paused' && getComputedStyle(document.querySelector('.optic-orbit')).animationPlayState==='paused')
    await motion.evaluate(async()=>{ await Promise.all(document.getAnimations().filter(a=>a.playState==='paused').map(a=>a.ready)); await new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))) })
    const paused=await transforms()
    await motion.waitForTimeout(150)
    assert.deepEqual(await transforms(),paused)
    await motion.getByRole('button',{name:'Resume optical animation'}).click()
    await motion.waitForFunction(t=>getComputedStyle(document.querySelector('.optic'),'::before').transform!==t.outer,paused)
    await motion.emulateMedia({reducedMotion:'reduce'})
    assert.equal(await motion.evaluate(()=>document.getAnimations().length),0)
    assert.equal(await motion.locator('.optic-motion').isVisible(),false)
    log('optical motion checks passed',{channel})
    await motion.close()
    log('interaction checks passed',{channel})
    if(channel==='chrome' && baseline){
      for(const profile of [{width:390,height:844},{width:1366,height:768}]){
        for(let i=0;i<3;i++)for(const route of ['/before/','/FyXcams/']){
          log('perf',{route,i,...await perf(browser,origin+route,profile)})
        }
      }
    }
  }finally{await browser.close()}
}
server.listen(0,'127.0.0.1',async()=>{
  try{
    check()
    for(const channel of (process.env.BROWSERS||'chrome,msedge').split(','))await run(channel,'http://127.0.0.1:'+server.address().port)
  }catch(e){console.error(e);process.exitCode=1}finally{server.close()}
})
