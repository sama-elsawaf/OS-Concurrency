# Supplied. Input columns: id,http_status,seconds,curl_exit
# Invoke with: awk -F, -v started="$started" -v finished="$finished" \
#   -f tools/summarize.awk requests.csv > summary.csv
NR > 1 {
    attempted++
    if ($2 == 200 && $4 == 0) { successful++; total_time += $3 }
    else failed++
}
END {
    elapsed = finished - started
    if (elapsed <= 0 || attempted == 0) {
        print "No requests or invalid test duration" > "/dev/stderr"
        exit 1
    }
    print "attempted,successful,failed,elapsed_seconds,requests_per_second,mean_success_seconds"
    mean = successful ? sprintf("%.6f", total_time/successful) : "NA"
    printf "%d,%d,%d,%.6f,%.6f,%s\n", attempted,successful,failed,elapsed,successful/elapsed,mean
}
