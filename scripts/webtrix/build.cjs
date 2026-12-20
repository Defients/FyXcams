// Run with --write to regenerate. Default mode checks the static page without writing.
const fs = require('node:fs')
const path = require('node:path')
const assert = require('node:assert/strict')
const hash = buf => require('node:crypto').createHash('sha256').update(buf).digest('hex')
const record = require('./release.json')
const root = path.resolve(__dirname, '../../website')
const template = fs.readFileSync(path.join(__dirname,'index.html.in'),'utf8')
const escape = s => String(s).replaceAll('&','&amp;').replaceAll('"','&quot;').replaceAll('<','&lt;').replaceAll('>','&gt;')

function render(r, dir=root) {
  assert.equal(r.product,'FyXcams')
  assert.match(r.version,/^\d+\.\d+\.\d+$/)
  assert.match(r.sha256,/^[0-9a-f]{64}$/)
  assert.equal(r.source,'https://github.com/Defients/FyxCams')
  assert.equal(r.notes,r.source+'/releases/tag/v'+r.version)
  const filename = new URL(r.zip).pathname.split('/').pop()
  assert.ok(filename.includes('-v'+r.version+'-') && filename.endsWith('.zip'))
  assert.ok(['https://raw.githubusercontent.com/Defients/FyxCams/main/downloads/',r.source+'/releases/download/v'+r.version+'/'].includes(r.zip.slice(0,-filename.length)))
  assert.equal(r.checksum,r.zip+'.sha256')
  const values = Object.fromEntries(Object.entries(r).map(([k,v])=>[k,escape(v)]))
  values.filename = escape(filename)
  values.title = 'FyXcams — Multiple virtual cameras for Windows 11'
  values.description = 'Turn monitors, windows and webcams into named virtual cameras on Windows 11. Preview each source, set its resolution and frame rate, and start cameras independently.'
  values.date = new Date(r.published+'T00:00:00Z').toLocaleDateString('en-US',{dateStyle:'long',timeZone:'UTC'})
  values.size = (r.bytes/1e6).toFixed(2)+' MB'
  values.download = '<a class="primary" href="'+values.zip+'">Download ZIP · v'+values.version+' <span aria-hidden="true">↓</span></a>'
  values.host = '<meta name="robots" content="noindex,nofollow">'
  for (const [key,img] of Object.entries(r.images)) {
    assert.match(img.file,/^[\w-]+(?:\.[\w-]+)*\.(jpg|png)$/)
    const bytes = fs.readFileSync(path.join(dir,'assets',img.file))
    assert.equal(bytes.length,img.bytes)
    assert.equal(hash(bytes),img.sha256)
    assert.equal(img.approved,true)
    const src = 'assets/'+img.file
    if(key==='logo'||key==='wordmark'){ values[key]=src; continue }
    const url=src+'?v='+encodeURIComponent(img.revision)
    const alt=escape(img.alt)
    values[key] = `<figure>
      <figcaption>${escape(img.edition)} interface · ${escape(img.caption)}</figcaption>
      <a class="zoom" href="${url}" aria-label="Enlarge image — ${alt}">
        <img src="${url}" width="${img.width}" height="${img.height}" alt="${alt}" loading="lazy">
      </a>
    </figure>`
    if(r.canonical && img.share){
      const base=new URL(r.canonical)
      assert.ok(base.protocol==='https:' && base.href.endsWith('/') && !base.search && !base.hash)
      const image=escape(new URL(url,base).href)
      values.host=`<link rel="canonical" href="${values.canonical}">
  <meta property="og:url" content="${values.canonical}">
  <meta property="og:image" content="${image}">
  <meta property="og:image:type" content="${img.file.endsWith('.png')?'image/png':'image/jpeg'}">
  <meta property="og:image:width" content="${img.width}">
  <meta property="og:image:height" content="${img.height}">
  <meta property="og:image:alt" content="${alt}">
  <meta name="twitter:image" content="${image}">
  <meta name="twitter:image:alt" content="${alt}">`
    }
  }
  return template.replace(/{{(\w+)}}/g,(_,k)=>{assert.ok(values[k]);return values[k]})
}
function check(dir=root){
  const html=fs.readFileSync(path.join(dir,'index.html'),'utf8')
  assert.ok(html.replaceAll('\r\n','\n')===render(record,dir).replaceAll('\r\n','\n'),'Generated page drift')
  for(const file of ['index.html','app.js','style.css']){
    const content=fs.readFileSync(path.join(dir,file),'utf8')
    assert.doesNotMatch(content,/localhost|127\.0\.0\.1|v1\.1\.0|\uFFFD/i)
    const prose=content.replace(/https:\/\/[^"\s]+|FyXcams\.(Controller|Install)\.exe|FyXcams-v[\d.]+-Portable-win-x64\.zip|assets\/fyxcams-[\w.-]+/g,'')
    for(const name of prose.match(/fyxcams/ig)||[]) assert.equal(name,'FyXcams')
  }
}
if(require.main===module){
  if(process.argv.includes('--write')) fs.writeFileSync(path.join(root,'index.html'),render(record))
  check()
  if(process.argv.includes('--production')) assert.ok(record.canonical,'No approved canonical route')
  console.log('Static page and asset checks passed. '+(record.canonical||'Private preview only.'))
}
module.exports={check,render,record,root,hash}
