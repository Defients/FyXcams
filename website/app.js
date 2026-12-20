'use strict'

const sources = document.querySelector('#sources')
const output = document.querySelector('#output')
const icons = [
  'M2 3h20v14H2z M12 17v4 M7 21h10',
  'M2 4h20v16H2z M2 9h20 M5 6.5h1 M8 6.5h1',
  'M5 10a7 7 0 1 0 14 0a7 7 0 1 0-14 0 M9 10a3 3 0 1 0 6 0a3 3 0 1 0-6 0 M12 17v4 M6 21h12'
]
const options = [...sources.children].map((row, i) => {
  const name = row.firstElementChild.textContent
  const detail = row.lastChild.textContent
  const button = document.createElement('button')
  button.innerHTML = `<svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" aria-hidden="true"><path d="${icons[i]}"/></svg>`
  button.append(name)
  button.addEventListener('click', () => {
    select(i)
    const wire = document.querySelector('.path')
    wire.classList.remove('pulse')
    void wire.offsetWidth
    wire.classList.add('pulse')
  })
  return {button, name, detail}
})
function select(index) {
  options.forEach(({button}, i) => button.setAttribute('aria-pressed', String(i === index)))
  const {name, detail} = options[index]
  const title = document.createElement('strong')
  title.textContent = ['Display camera', 'Presentation camera', 'Face camera'][index]
  output.replaceChildren(title, detail)
}
sources.replaceChildren(...options.map(o => o.button))
select(0)

const modal = document.querySelector('dialog')
const enlarged = modal.querySelector('img')
let opener
if (typeof modal.showModal === 'function') {
  for (const link of document.querySelectorAll('.zoom')) {
    link.addEventListener('click', event => {
      if (event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return
      event.preventDefault()
      opener = link
      enlarged.src = link.href
      enlarged.alt = link.querySelector('img').alt
      modal.showModal()
    })
  }
  modal.querySelector('button').addEventListener('click', () => modal.close())
  modal.addEventListener('click', event => {
    if (event.target !== modal) return
    const r = modal.getBoundingClientRect()
    if (event.clientX < r.left || event.clientX > r.right ||
        event.clientY < r.top || event.clientY > r.bottom) modal.close()
  })
  modal.addEventListener('close', () => opener?.focus({preventScroll:true}))
}

const copy = document.querySelector('#copy')
copy.hidden = false
copy.addEventListener('click', async () => {
  const feedback = document.querySelector('#feedback')
  try {
    await navigator.clipboard.writeText(document.querySelector('#digest').textContent)
    feedback.textContent = 'Hash copied.'
  } catch {
    feedback.textContent = 'Select the hash and copy it manually.'
  }
})

function revealAnswer() {
  const target = document.getElementById(location.hash.slice(1))
  if (target?.matches('details')) target.open = true
}
window.addEventListener('hashchange', revealAnswer)
revealAnswer()

// Keep the FYX emblem steady while its surrounding optical tracks orbit.
const optic = document.querySelector('.optic')
const motionButton = optic?.querySelector('.optic-motion')
if (motionButton) {
  optic.dataset.motion = 'on'
  motionButton.hidden = false
  motionButton.addEventListener('click', () => {
    const paused = optic.dataset.paused !== 'true'
    optic.dataset.paused = String(paused)
    motionButton.setAttribute('aria-pressed', String(paused))
    motionButton.setAttribute('aria-label', paused ? 'Resume optical animation' : 'Pause optical animation')
  })
}
