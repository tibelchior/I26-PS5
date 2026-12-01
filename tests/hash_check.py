# Usage: hash_test output on stdin.
import hashlib, sys
data = bytes((i * 31 + (i >> 8)) & 255 for i in range(100000))
kinds = [hashlib.md5, hashlib.sha1, hashlib.sha256, hashlib.sha384, hashlib.sha512]
count = wrong = 0
for line in sys.stdin:
    k, n, digest = line.split()
    count += 1
    wrong += kinds[int(k)](data[:int(n)]).hexdigest() != digest
print(f"digests {count}, wrong {wrong}")
sys.exit(1 if wrong or count != 3020 else 0)
