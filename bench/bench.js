import autocannon from 'autocannon'
const url = process.argv[2] || 'http://127.0.0.1:8080/index.html'
autocannon({ url, connections: 128, duration: 30 }).on('done', r => {
  console.log(JSON.stringify({
    req_s_avg: r.requests.average,
    p95: r.latency.p95,
    p99: r.latency.p99,
    bytes_s: r.throughput.average
  }, null, 2))
})
