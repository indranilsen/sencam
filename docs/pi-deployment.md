# Manual deployment to the Raspberry Pi

Requires the GitHub CLI (`gh`) on your computer. Run these from your computer
unless noted.

```
RUN_ID=$(gh run list --repo indranilsen/sencam --workflow CI --branch main \
  --status success --limit 1 --json databaseId --jq '.[0].databaseId')
gh run download "$RUN_ID" --repo indranilsen/sencam \
  --name sencam-linux-arm64 --dir /tmp/sencam-dist
scp /tmp/sencam-dist/sencam isen@rpi3b.local:~/sencam
ssh isen@rpi3b.local 'chmod +x ~/sencam && ~/sencam; echo "exit status: $?"'
```

Expected output:

```
SenCam starting
exit status: 0
```

The artifact can also be downloaded from the run's page in the GitHub Actions
UI. Artifacts do not preserve the executable bit, hence the `chmod +x`.
