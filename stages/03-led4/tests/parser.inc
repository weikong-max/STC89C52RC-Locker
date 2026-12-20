static void load_hex(const char *path) {
    FILE *file=fopen(path,"r");
    char s[600];
    unsigned val[260],i,addr,n,sum,count=0,end=0;
    CHECK(file);
    while (fgets(s,sizeof s,file)) {
        CHECK(!end && s[0]==':' && sscanf(s+1,"%2x",&n)==1);
        sum=0;
        for(i=0;i<n+5;++i) {
            CHECK(sscanf(s+1+2*i,"%2x",&val[i])==1);
            sum+=val[i];
        }
        CHECK((sum&255)==0);
        addr=256*val[1]+val[2];
        if (val[3]==1) {CHECK(n==0 && addr==0);end=1;continue;}
        CHECK(val[3]==0 && addr+n<=sizeof rom);
        for(i=0;i<n;++i) {
            CHECK(!seen[addr+i]);
            seen[addr+i]=1;
            rom[addr+i]=(byte)val[i+4];
            count++;
        }
    }
    fclose(file);
    CHECK(end && rom[0]==2 && rom[11]==2);
    printf("PASS Intel HEX checksum/overlap/EOF/vectors, %u bytes\n",count);
}
