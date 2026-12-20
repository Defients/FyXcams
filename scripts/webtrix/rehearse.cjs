// Offline integrity and rollback fixtures. No network, extraction or execution.
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict')
const {check,render,record:r,root,hash}=require('./build.cjs')
const filename=new URL(r.zip).pathname.split('/').pop()
const local=name=>fs.readFileSync(path.resolve(root,'../downloads',name))
const good={status:200,url:r.zip,body:local(filename),sidecar:local(filename+'.sha256').toString().trim(),
  tag:'v'+r.version,draft:false,prerelease:false,notes:r.notes,assetDigest:'sha256:'+r.sha256}
function validate(a){
  assert.equal(a.status,200)
  assert.equal(a.url,r.zip)
  assert.equal(a.tag,'v'+r.version)
  assert.equal(a.draft,false)
  assert.equal(a.prerelease,false)
  assert.equal(a.notes,r.notes)
  assert.equal(a.body.length,r.bytes)
  assert.equal(a.body.readUInt32LE(),0x04034b50)
  assert.equal(hash(a.body),r.sha256)
  assert.equal(a.assetDigest,'sha256:'+r.sha256)
  assert.equal(a.sidecar,r.sha256+'  '+filename)
}
validate(good)
const altered=Buffer.from(good.body)
altered[100]^=1
const cases={corruption:{body:altered},stale:{tag:'v1.0.0'},host:{url:'https://example.invalid/file.zip'},
  missing:{status:404},html:{body:Buffer.from('<html>Missing</html>')},noSidecar:{sidecar:null},
  mixedPair:{sidecar:r.sha256+'  wrong.zip'},draft:{draft:true},candidate:{prerelease:true},digest:{assetDigest:'sha256:0'}}
for(const [name,patch] of Object.entries(cases))assert.throws(()=>validate({...good,...patch}),name)
console.log('Archive accepted. Rejected:',Object.keys(cases).join(', '))
const stage=fs.mkdtempSync(path.join(os.tmpdir(),'webtrix-test-'))
const saved=path.join(stage,'known')
const active=path.join(stage,'active')
fs.cpSync(root,saved,{recursive:true})
fs.cpSync(saved,active,{recursive:true})
const restore=()=>{
  fs.cpSync(saved,active,{recursive:true,force:true})
  check(active)
  for(const file of ['index.html','app.js','style.css'])assert.deepEqual(fs.readFileSync(path.join(active,file)),fs.readFileSync(path.join(saved,file)))
  validate(good)
}
for(const file of ['assets/'+r.images.browse.file,'index.html','app.js']){
  fs.writeFileSync(path.join(active,file),'partial upload')
  assert.throws(()=>{check(active);assert.deepEqual(fs.readFileSync(path.join(active,file)),fs.readFileSync(path.join(saved,file)))})
  restore()
}
for(const value of [r.zip,'v'+r.version,r.canonical||'noindex,nofollow']){
  const stale=render(r).replace(value,'stale')
  fs.writeFileSync(path.join(active,'index.html'),stale)
  assert.throws(()=>check(active))
  restore()
}
const trial=render({...r,canonical:'https://example.invalid/product/'})
assert.ok(trial.includes('https://example.invalid/product/assets/'+r.images.studio.file))
assert.ok(!trial.includes('noindex'))
assert.throws(()=>render({...r,canonical:'http://example.invalid/'}))
assert.throws(()=>render({...r,version:'1.1.0-rc'}))
console.log('6 isolated rollback cycles restored. Canonical metadata checked.',stage)
function lum(hex){
  const linear=hex.match(/../g).map(c=>parseInt(c,16)/255).map(c=>c<=.04045?c/12.92:((c+.055)/1.055)**2.4)
  return linear.reduce((sum,c,i)=>sum+c*[.2126,.7152,.0722][i],0)
}
for(const [fg,bg,goal] of [['ffffff','c01c3b',4.5],['ffffff','901027',4.5],['c7bcc0','421221',4.5],['ceaf7d','421221',4.5],['ff6278','421221',3],['fff3e9','5d1022',4.5],['ffe2ac','421221',3],['967d6b','20161c',3]]){
  const ratio=(lum(fg)+.05)/(lum(bg)+.05)
  console.log(fg,bg,ratio.toFixed(2))
  assert.ok(ratio>=goal)
}
