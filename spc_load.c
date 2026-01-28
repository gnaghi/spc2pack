
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "types.h"
#include "spc_struct.h"
#include "spc_load.h"

/* Suppress unused result warnings */
#define IGNORE_RESULT(x) do { if(x) {} } while(0)

int IsNumeric(char *str, u32 length)
{
	u32 c = 0;
	while (c<length && isdigit(str[c])) c++;
	if(c==length || str[c]==0)
		return c;
	else
		return -1;
}

int CountNumbers(char *str, u32 length)
{
	u32 c = 0;
	while (c<length && isdigit(str[c])) c++;
	return c;
}

int IsDate(char *str, u32 length)
{
	u32 c = 0;
	while (c<length && (isdigit(str[c]) || str[c]=='/' || str[c]=='-')) c++;
	if(c==length || str[c]==0)
		return c;
	else
		return -1;
}

int spc_load(char *filename, spc_struct *s, spc_idx6_table *t)
{
	FILE			*fp;
	u8				buf[8];
	u32 offset;
	spc_header		*h =& s->header;
	spc_id666_text	*it = &s->tag_text;
	spc_id666_bin	*ib = &s->tag_binary;
	
	spc_idx6_header	idx6h;
	spc_idx6_sub_header *idx6sh;

	int i, j, k, l,m,d,y;

	fp = fopen(filename, "rb");
	if(fp == NULL){
		// invalid
		printf("*** spc_load() : couldn't load file %s\n", filename);
		return SPC_LOAD_FILEERR;
	}
	//printf("*** spc_load() : opened %s\n", filename);

	if(s == NULL) return SPC_LOAD_UNDEFINED;
	memset(s, 0, sizeof(spc_struct));
	memset(t, 0, sizeof(spc_idx6_table));

	// read header
	IGNORE_RESULT(fread(h, 1, 37, fp));
	if(strncmp((const char*)h->header, "SNES-SPC700 Sound File Data", 27) != 0){
		// not an SPC!
		printf("*** spc_load() : invalid header\n");
		return SPC_LOAD_INVALID;
	}
	
	//printf("version minor %d\n", h->version_minor);
 
	// read cpu registers
	IGNORE_RESULT(fread(&s->cpu_regs, 1, 9, fp));

	IGNORE_RESULT(fread(it, 1, 210, fp));
	if(h->id3_tag_present){
		//printf("id666 tag here\n");

		// start by assuming it's binary
		s->tag_format = SPC_TAG_PREFER_BINARY;

		i = IsNumeric((char*)&it->song_length_secs,3);
		j = IsNumeric((char*)&it->fade_length_ms,5);
		k = IsDate((char*)&it->date_dumped[0],11);

		if (!(i | j | k))
		{
			if (it->channel_disable == 1 && it->emulator == 0)
				s->tag_format = SPC_TAG_BINARY;	
		}
		else
		{
			if (i != -1 && j != -1)	//If no time or time is text
			{
				if (k > 0)
					s->tag_format = SPC_TAG_TEXT;
				else
				{
					if (k == -1)
					{
						if (!((u32*)&it->date_dumped)[1])
							s->tag_format = SPC_TAG_BINARY;
						else
							s->tag_format = SPC_TAG_TEXT;
					}
					else
					{
						if((it->fade_length_ms[4] == 0) && (isascii(it->song_artist[0]) && (it->song_artist[0] != 0)))
							s->tag_format = SPC_TAG_TEXT;	//Conclusively text.
						if((i == 3) || (j == 5))
							s->tag_format = SPC_TAG_TEXT;
					}
				}
			}
		}

		if(s->tag_format == SPC_TAG_PREFER_BINARY)
			s->tag_format = SPC_TAG_BINARY;


		if(s->tag_format == SPC_TAG_TEXT){
			//printf("tag format : text\n");
			i = CountNumbers((char*)&it->date_dumped[0],11);
			j = CountNumbers((char*)&it->date_dumped[i+1],11-i-1);
			k = CountNumbers((char*)&it->date_dumped[i+1+j+1],11-j-1);

			if((i==4 && j>0 && j<=2 && k>0 && k<=2) || (i>0 && i<=2 && j>0 && j<=2 && k==4))
			{

				if(i==4)	//YYYY.MM.DD format.
				{
					for(l=0,y=0;l<i;l++)
					{
						y*=10;
						y+=(it->date_dumped[l]-48);
					}
					for(l=(i+1),m=0;l<(i+1+j);l++)
					{
						m*=10;
						m+=(it->date_dumped[l]-48);
					}
					for(l=(i+1+j+1),d=0;l<(i+1+j+1+k);l++)
					{
						d*=10;
						d+=(it->date_dumped[l]-48);
					}
				}
				else
				{
					for(l=0,m=0;l<i;l++)
					{
						m*=10;
						m+=(it->date_dumped[l]-48);
					}
					for(l=(i+1),d=0;l<(i+1+j);l++)
					{
						d*=10;
						d+=(it->date_dumped[l]-48);
					}
					for(l=(i+1+j+1),y=0;l<(i+1+j+1+k);l++)
					{
						y*=10;
						y+=(it->date_dumped[l]-48);
					}
				}
				if(m > 12)
				{
					i = m;
					m = d;
					d = i;
				}

				if ((m == 0) || (m > 12) || (d == 0) || (d > 31) || (y < 1900) || (y > 2999))
					s->date = 0;
				else
					s->date = ((m / 10) << 28) |
							((m % 10) << 24) |
							((d / 10) << 20) |
							((d % 10) << 16) |
							(((y / 100) / 10) << 12) |
							(((y / 100) % 10) << 8) |
							(((y % 100) / 10) << 4) |
							(((y % 100) % 10) << 0);
			}
			else
				s->date = 0;	//Impossible or zero.
			
			// impossible, or zero
			if(s->date > 0x99999999) s->date = 0;
			//printf("date: %08x\n", s->date);

			memcpy(buf, &it->song_length_secs, 3); buf[4] = 0;
			s->song_length = atoi((const char*)buf)*64000;
			memcpy(buf, &it->fade_length_ms, 5); buf[6] = 0;
			s->fade_length = atoi((const char*)buf)*64;
		}else{
			// binary
			//printf("tag format : binary\n");

			y = (ib->date_dumped >> 16) & 0xffff;
			m = (ib->date_dumped >> 8) & 0xff;
			d = (ib->date_dumped >> 0) & 0xff;

			if(m > 12)
			{
				i = m;
				m = d;
				d = i;
			}

			if ((m == 0) || (m > 12) || (d == 0) || (d > 31) || (y < 1900) || (y > 2999))
				s->date = 0;
			else
				s->date = ((m / 10) << 28) |
						((m % 10) << 24) |
						((d / 10) << 20) |
						((d % 10) << 16) |
						(((y / 100) / 10) << 12) |
						(((y / 100) % 10) << 8) |
						(((y % 100) / 10) << 4) |
						(((y % 100) % 10) << 0);

			//printf("date: %08x\n", s->date);

			memcpy(&s->song_length, &ib->song_length_secs, 4);
			s->song_length &= 0x00FFFFFF;
			s->song_length *= 64000;
			memcpy(&s->fade_length, &ib->fade_length_ms, 4);
			s->fade_length *= 64;
		}
		//printf("song title: %s\ngame title: %s\n", it->song_title, it->game_title);
		
	}

	// read ram dumps
	IGNORE_RESULT(fread(&s->ram_dumps.ram, 1, 65536, fp));
	IGNORE_RESULT(fread(&s->ram_dumps.dsp_regs, 1, 128, fp));
	IGNORE_RESULT(fread(&s->ram_dumps.unused, 1, 64, fp));
	IGNORE_RESULT(fread(&s->ram_dumps.extra_ram, 1, 64, fp));

	// Read extended ID666 info
	IGNORE_RESULT(fread(&idx6h.header, 1, 8, fp));
	if(strncmp((const char*)&idx6h.header, "xid6", 4) == 0){
		IGNORE_RESULT(fread(&idx6h.data[0], 1, idx6h.size, fp));
		
		offset = 0;
		while(offset<idx6h.size)
		{
			idx6sh = (spc_idx6_sub_header*)&idx6h.data[offset];
			switch(idx6sh->ID)
			{
			case IDX6_SONGNAME:
				memcpy(&t->song_title, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_ARTISTNAME:
				memcpy(&t->song_artist, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_COMMENTS:
				memcpy(&t->comments, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_DUMPERNAME:
				memcpy(&t->dumper_name, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_PUBNAME:
				memcpy(&t->pub_name, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_GAMENAME:
				memcpy(&t->game_title, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_OSTTITLE:
				memcpy(&t->ost_title, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_OSTDISC:
				memcpy(&t->ost_disc, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), 1);
				break;
			case IDX6_OSTTRACK:
				memcpy(&t->ost_track, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), 2);
				break;
			case IDX6_COPYRIGHT:
				memcpy(&t->copyright, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), 2);
				break;
			case IDX6_INTROLEN:
				memcpy(&t->intro_len, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_LOOPLEN:
				memcpy(&t->loop_len, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_ENDLEN:
				memcpy(&t->end_len, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_FADELEN:
				memcpy(&t->fade_len, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			case IDX6_MUTECHAN:
				memcpy(&t->muted_channels, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), 1);
				break;
			case IDX6_LOOPNUM:
				memcpy(&t->loop_count, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), 1);
				break;
			case IDX6_AMPVAL:
				memcpy(&t->amp_val, ((idx6sh->Type)?idx6sh->data:(u8*)&idx6sh->Length), ((idx6sh->Type)?idx6sh->Length:2));
				break;
			}
			offset += 4 + ((idx6sh->Type)?((idx6sh->Length+3)&(~3)):0);
			
		}

	}
	

	fclose(fp);
	return SPC_LOAD_SUCCESS;

}
