// Exercise the exact preview + warning logic from portal_page.h against real inputs.
function nameNow(v, ph){ return (v.trim() || ph || 'Dryer'); }
function preview(v, ph){
  const n = nameNow(v, ph);
  return {
    done:   n + ' is done',
    body:   n + ' finished after 34 minutes.',
    nag:    'Still in the ' + n,
    nagbody:'Laundry has been sitting in the ' + n + ' for 15 minutes.',
    warn:   n.length > 14
  };
}
let fails = 0;
function t(v, ph, wantWarn, label){
  const p = preview(v, ph);
  const ok = p.warn === wantWarn;
  const maxLen = Math.max(p.body.length, p.nagbody.length);
  console.log(`  [${ok?'PASS':'FAIL'}] ${label}`);
  console.log(`         "${p.done}" / "${p.nag}"`);
  console.log(`         longest body ${maxLen} ch, warning ${p.warn?'shown':'hidden'}`);
  if(!ok) fails++;
}
console.log();
t('',               'Dryer',  false, 'empty falls back to placeholder');
t('Dryer',          'Dryer',  false, 'short name, no warning');
t('Washer',         'Dryer',  false, 'washer, no warning');
t('Basement',       'Dryer',  false, '8 chars, no warning');
t('Basement dryer', 'Dryer',  false, '14 chars, right at the limit');
t('Basement dryer 2','Dryer', true,  '16 chars, warning shown');
t('The big dryer downstairs','Dryer', true, 'clearly too long');
t('   Dryer   ',    'Dryer',  false, 'whitespace trimmed');
console.log(`  ${fails? 'FAILED':'ALL PASSED'} (${fails} failures)\n`);
process.exit(fails?1:0);
